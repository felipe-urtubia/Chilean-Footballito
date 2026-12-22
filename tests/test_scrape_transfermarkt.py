"""Pruebas sin conexiones de red y sin usar las partidas del juego."""
import csv
import io
import json
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import scrape_transfermarkt as scraper
from tools import roster_files as files
from tools import roster_crosscheck as check


class Sources(unittest.TestCase):
    def test_midfield_and_names(self):
        for role in ["Central Midfield", "Defensive Midfield", "Volante defensivo", "Mediocentro"]:
            self.assertEqual(scraper.normalize_position(role), "MED")
        self.assertEqual(scraper.finalize_position("Jorge Gatica", "Jorge Gatica Central Midfield"),
                         ("MED", "Central Midfield"))
        self.assertEqual(scraper.finalize_position("Carlos", "Defensive Midfield"), ("MED", "Holding Midfield"))
        self.assertEqual(scraper.normalize_position("Left-Back"), "DEF")
        self.assertEqual(scraper.normalize_position("Centre-Forward"), "DEL")
        self.assertEqual(scraper.normalize_position("Diego Castillo"), "N/A")
        self.assertEqual(scraper.finalize_position("Alan Medina", "Alan Medina Right Winger"),
                         ("DEL", "Right Winger"))

    def test_tm_season(self):
        html = """<title>Chile 2026</title><select name="saison_id">
        <option value="2026">2027</option><option selected value="2025">2026</option></select>
        <table class="items"><tr><td><a href="/club/startseite/verein/8/saison_id/2025">Equipo</a>
        <a href="/club/startseite/verein/3/saison_id/2024">Otro año</a></td></tr></table>"""
        with patch.object(scraper, "get", return_value=html) as get:
            teams = scraper.discover_tm("CLPD", "liga", None, 2026)
            self.assertEqual(len(teams), 1)
            self.assertIn("/saison_id/2025", get.call_args.args[0])
            self.assertIn("/kader/verein/8/saison_id/2025", scraper.squad_url_tm(teams[0]))
            with self.assertRaises(ValueError):
                scraper.discover_tm("CLPD", "liga", None, 2027)

    def test_tm_nested_rows(self):
        row = """<tr><td class="rueckennummer"><div>17</div></td><td class="posrela">
        <table><tr><td class="hauptlink"><a href="/juan/profil/spieler/90">Juan Núñez</a></td></tr>
        <tr><td>Central Midfield</td></tr></table></td><td>05/10/2000 (26)</td>
        <td><img class="flaggenrahmen" title="Chile"><img class="flaggenrahmen" alt="Perú"></td>
        <td class="rechts hauptlink">€250k</td></tr>"""
        html = '<title>Club 2026</title><table class="items"><tbody>'+row*2+'</tbody></table>'
        with patch.object(scraper, "get", return_value=html):
            players = scraper.scrape_tm_players("https://example.org/saison_id/2025", None)
        self.assertEqual(len(players), 1)
        self.assertEqual([players[0][k] for k in files.OUT_FIELDS if k not in ("source", "position_raw")],
                         ["Juan Núñez", "MED", "26", "17", "€250k", "Chile / Perú", "tm:90"])

    def test_eec_query_age_and_nationality(self):
        league = '<h1>Tercera A 2026</h1><table><tr><td><a href="/joomsport_team/qa/?sid=88">Prueba</a></td></tr></table>'
        club = """<table><thead><tr><th>Dorsal</th><th>Nombre</th><th>Posición</th></tr></thead>
        <tr><td>08</td><td><a href="/joomsport_player/70/?sid=88">Juan</a></td><td>Volante</td></tr></table>"""
        profile = "<p>Fecha de nacimiento: 12 de marzo de 2002</p><table><tr><td>Nacionalidad:</td><td>Chile</td></tr></table>"
        with patch.object(scraper.time, "sleep"), patch.object(scraper, "get", side_effect=[league, club, profile]):
            teams = scraper.discover_eec(scraper.season_url("a", 2026), None)
            self.assertTrue(teams[0][1].endswith("?sid=88"))
            rows = scraper.scrape_eec_players(teams[0][1], None, {}, 2025)
        self.assertEqual((rows[0]["number"], rows[0]["nationality"], rows[0]["age"]), ("8", "Chile", "23"))
        self.assertIn("?sid=88", rows[0]["source"])

    def test_empty_source(self):
        with patch.object(scraper, "get", return_value=None):
            self.assertEqual(scraper.discover_tm("CLPD", "liga", None), [])
            self.assertEqual(scraper.discover_eec(scraper.season_url("b", 2026), None), [])


class Crosscheck(unittest.TestCase):
    def test_cobreloa_list_only(self):
        cards = "".join(
            f'<div class="cbp-ficha"><a class="cbp-enlace" href="/player/p{i}/">'
            f'<span class="cbp-nombre">Jugador {i}</span><span class="cbp-dorsal">{i}</span>'
            '<span class="cbp-posicion">Defensa</span><span class="cbp-origen">CHI</span></a></div>'
            for i in range(1, 16))
        soup = '<title>Primera B 2026 - Cobreloa</title>' + cards
        players = check.parse_club(soup)
        self.assertEqual(len(players), 15)
        self.assertEqual(players[0][:4], ("Jugador 1", "1", "Defensa", "CHI"))
        with self.assertRaises(ValueError):
            check.parse_club(soup.replace("2026", "2025"))
        with self.assertRaises(ValueError):
            check.parse_club("<title>Cobreloa 2026</title>")

    def test_standings_and_zone_order(self):
        def table(url):
            group = next(group for _, group, u in check.TABLES if u == url)
            title = "Tercera A" if group == "Único" else "Tercera B " + group
            links = "".join(f'<tr><td><a href="/joomsport_team/{group}{i}/">{group} {i}</a></td></tr>'
                            for i in range(14))
            return f'<title>{title} 2026</title><table class="jsStandings">{links}</table>'
        clubs = {d: {} for d, _, _ in check.TABLES}
        for division, group, _ in check.TABLES:
            clubs[division].update({f"{group} {i}": f"{group} {i}" for i in range(14)})
        with patch.object(check, "read_index", side_effect=lambda _, d: clubs[d]), \
             patch.object(check, "read_players", return_value=[]):
            self.assertEqual(len(check.standings(None, table)), 42)
            group = clubs["tercera division b"]
            group["Norte 0"] = group.pop("Norte 0")
            with self.assertRaisesRegex(ValueError, "zona"):
                check.standings(None, table)

    def test_reports_cannot_install(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d).resolve()
            with patch.object(check, "standings", side_effect=ValueError("sin datos")):
                self.assertEqual(check.run(root, root / "contraste", lambda _: None), 1)
            self.assertTrue((root / "contraste" / "estado.txt").is_file())
            self.assertFalse((root / "contraste" / "informe.json").exists())
            self.assertFalse(list(root.rglob("players.csv")))


class Installation(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.home = Path(tmp.name).resolve()
        self.root = self.home / "data" / "LigaChilena"
        self.out = self.home / "vista"
        self.div = "primera b"
        self.folder = "Club QA"
        self.team = self.root / self.div / self.folder
        self.team.mkdir(parents=True)
        (self.root / "competition_rules.csv").write_text(
            "id,expected_team_count,max_squad_size\nprimera b,1,30\n", encoding="utf8")
        self.index = self.team.parent / "teams.txt"
        self.index.write_text("# Datos locales\nNombre QA|Club QA\n", encoding="utf8")
        self.csv = self.team / "players.csv"
        self.rows = []
        for i, role in enumerate(["Goalkeeper"]*2 + ["Centre-Back"]*4 + ["Left-Back"]*2 +
                                 ["Central Midfield"]*6 + ["Right Winger"]*4):
            self.rows.append(dict(name=f"Jugador {i}", position=scraper.normalize_position(role),
                                  position_raw=role, age="24", number=str(i+1), nationality="Chile",
                                  market_value="€100k", source="https://example.org", player_id=f"tm:{i}"))
        files.write_outputs(self.team, self.rows)
        self.before = self.csv.read_bytes()
        self.rows[-1] = dict(self.rows[-1], name="Jugador nuevo", player_id="tm:70")
        self.rows[0]["market_value"] = "N/A"

    def preview(self, single=True):
        return files.save_preview(self.root, self.out, {self.div: {self.folder: ("Nombre QA", self.rows)}},
                                  [], 2026, single, True, True)

    def install(self):
        return files.apply_preview(self.root, self.out, [self.div], 2026)

    def test_preview_backup_and_install(self):
        self.assertEqual(self.preview(False), 0)
        self.assertEqual(self.csv.read_bytes(), self.before)
        with (self.out / "cambios.csv").open(encoding="utf-8-sig") as f:
            self.assertEqual({r["tipo"] for r in csv.DictReader(f)}, {"alta", "baja"})
        self.assertEqual(self.install(), 0)
        backup = next((self.root.parent / "LigaChilena_respaldos").rglob("players.csv"))
        self.assertEqual(backup.read_bytes(), self.before)
        self.assertIn("Nombre QA|Club QA", self.index.read_text(encoding="utf8"))
        self.assertIn("Jugador nuevo", self.csv.read_text(encoding="utf8"))
        self.assertEqual(files.read_players(self.root, self.div, self.folder)[0]["market_value"], "€100k")
        self.assertTrue((self.team / "players.json").is_file())
        self.assertTrue((self.team / "players.txt").is_file())

    def test_failed_download_cannot_install_old_preview(self):
        self.assertEqual(self.preview(), 0)
        self.assertEqual(files.save_preview(self.root, self.out, {}, ["Sin equipos"], 2026, False), 1)
        with self.assertRaises(ValueError):
            self.install()
        self.assertEqual(self.csv.read_bytes(), self.before)

    def test_stale_game_and_tampered_preview(self):
        self.preview()
        self.csv.write_bytes(self.before+b"\n")
        with self.assertRaisesRegex(ValueError, "cambió"):
            self.install()
        self.csv.write_bytes(self.before)
        p = self.out / self.div / self.folder / "players.csv"
        p.write_bytes(p.read_bytes()+b"\n")
        with self.assertRaisesRegex(ValueError, "modificada"):
            self.install()

    def test_invalid_lineup(self):
        self.rows[0]["age"] = "N/A"
        self.rows[1]["position"] = "N/A"
        self.assertEqual(self.preview(), 1)
        self.assertTrue(json.loads((self.out / "informe.json").read_text(encoding="utf8"))["errores"])
        with self.assertRaises(ValueError):
            self.install()

    @unittest.skipUnless(files.os.name == "nt", "Permisos de Windows")
    def test_windows_publish_inherits_destination_permissions(self):
        real_replace = files.os.replace
        def check_parent(source, target):
            self.assertEqual(Path(source).parent, Path(target).parent)
            real_replace(source, target)
        with patch.object(files.os, "replace", side_effect=check_parent) as replace:
            self.assertEqual(self.preview(), 0)
            self.assertEqual(self.install(), 0)
        self.assertTrue(replace.called)

    def test_failure_rolls_back(self):
        self.preview()
        real_replace = files.os.replace
        def refuse_json(src, dest):
            if dest.suffix == ".json":
                raise PermissionError("locked")
            real_replace(src, dest)
        with patch.object(files.os, "replace", side_effect=refuse_json), self.assertRaises(PermissionError):
            self.install()
        self.assertEqual(self.csv.read_bytes(), self.before)
        self.assertFalse((self.team / "players.json").exists())
        self.assertEqual(set(self.team.iterdir()), {self.csv})

    def test_offline_import(self):
        with patch.object(scraper, "GAME_DIR", self.root):
            source = self.home / "origen"
            files.write_outputs(source / self.div / self.folder, self.rows)
            args = ["--from-dir", str(source), "--division", self.div, "--team", self.folder,
                    "--outdir", str(self.out), "--season", "2026"]
            self.assertEqual(scraper.main(args), 0)
            self.assertEqual(self.install(), 0)
            self.assertIn("Jugador nuevo", self.csv.read_text(encoding="utf8"))

    def test_path_protection(self):
        for folder in ["..", "NUL", "   "]:
            with self.assertRaises(ValueError):
                files.safe_folder(folder)
        with self.assertRaises(ValueError):
            files.location(self.root, "../saves")
        with patch.object(scraper, "GAME_DIR", self.root), patch("sys.stderr", io.StringIO()), self.assertRaises(SystemExit):
            scraper.main(["--outdir", str(self.root)])

    def test_complete_division_changes_list_without_deleting_old_folder(self):
        clubs = {self.div: {"Nuevo": ("Nuevo Club", self.rows)}}
        self.assertEqual(files.save_preview(self.root, self.out, clubs, [], 2026, False), 0)
        self.assertEqual(self.install(), 0)
        self.assertEqual(files.read_index(self.root, self.div), {"Nuevo": "Nuevo Club"})
        self.assertEqual(self.csv.read_bytes(), self.before)

    def test_season_and_missing_clubs(self):
        self.assertEqual(self.preview(), 0)
        with self.assertRaisesRegex(ValueError, "temporada"):
            files.apply_preview(self.root, self.out, [self.div], 2025)
        clubs = {self.div: {"Equipo 1": ("Equipo 1", self.rows), "Equipo 2": ("Equipo 2", self.rows)}}
        self.assertEqual(files.save_preview(self.root, self.out, clubs, [], 2026, False), 1)
        self.assertEqual(self.csv.read_bytes(), self.before)


if __name__ == "__main__":
    unittest.main()

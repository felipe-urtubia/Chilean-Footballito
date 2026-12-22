"""Contraste independiente de 2026. Estos informes nunca se usan para instalar planteles."""
import csv
import re
import tempfile
from collections import Counter
from pathlib import Path
from urllib.parse import urljoin

from bs4 import BeautifulSoup

from tools.roster_files import NA, key, publish, read_index, read_players

COBRELOA = "https://cobreloa.cl/list/plantel-2026/"
TABLES = (
    ("tercera division a", "Único", "https://3division.cl/joomsport_season/tercera-a-2026/"),
    ("tercera division b", "Norte", "https://3division.cl/joomsport_season/tercera-b-norte-2026/"),
    ("tercera division b", "Sur", "https://3division.cl/joomsport_season/tercera-b-sur-2026/"),
)
# Alias de la fuente de clasificación. No cambian los nombres del juego.
ALIASES = {
    "naval de talcahuano": "Naval",
    "tricolor de paine": "Tricolor Municipal",
    "buenos aires": "Buenos Aires de Parral",
    "cdsc iberia": "Iberia",
    "arturo fernandez vial": "Fernández Vial",
    "rep ind de hualqui": "República Independiente de Hualqui",
    "deportivo pumanque": "Pumanque",
    "conchali efc": "EFC Conchalí",
}


def field(card, selector):
    element = card.select_one(selector)
    return element.get_text(" ", strip=True) if element else ""


def parse_club(html):
    soup = BeautifulSoup(html, "html.parser")
    title = key(field(soup, "title"))
    if "2026" not in title or "cobreloa" not in title:
        raise ValueError("La página de Cobreloa no confirma la temporada 2026.")
    players = {}
    for card in soup.select(".cbp-ficha"):
        name = field(card, ".cbp-nombre")
        link = card.select_one("a.cbp-enlace[href]")
        if not key(name) or not link:
            raise ValueError("Ficha de Cobreloa incompleta.")
        url = urljoin(COBRELOA, link["href"])
        if not url.startswith("https://cobreloa.cl/player/"):
            raise ValueError("Ficha externa a Cobreloa.")
        if url in players:
            continue
        country = re.search(r"\b[A-Z]{3}\b", field(card, ".cbp-origen"))
        players[url] = (name, field(card, ".cbp-dorsal") or NA, field(card, ".cbp-posicion") or NA,
                        country[0] if country else NA, url)
    if len(players) < 15:
        raise ValueError("La página de Cobreloa no contiene un plantel suficiente para comparar.")
    return list(players.values())


def club_rows(root, players):
    local = {key(p["name"]): p for p in read_players(root, "primera b", "CD Cobreloa")}
    exact = {key(p[0]) for p in players}
    result = []
    for name, number, role, country, url in players:
        match = local.pop(key(name), None)
        status = "Coincide por nombre" if match else "Solo en la web"
        # Una coincidencia parcial solo se marca para revisión. Reservar las
        # coincidencias exactas y no resolver automáticamente nombres ambiguos.
        parts = key(name).split()
        if not match and len(parts) >= 3:
            candidates = [token for token in local if token not in exact and
                          len(token.split()) == 2 and token.split()[0] == parts[0] and
                          token.split()[1] in parts[1:]]
            if len(candidates) == 1:
                match = local.pop(candidates[0])
                status = "Posible coincidencia. Revisar nombre"
        result.append((status, name, number, role, country, match["name"] if match else "",
                       match["position"] if match else "", url))
    for p in local.values():
        status = "Generado en el juego" if p["source"].startswith("generated") else "Solo en el juego"
        result.append((status, "", "", "", "", p["name"], p["position"], ""))
    return result


def standings(root, fetch):
    result, seen = [], set()
    for division, group, url in TABLES:
        soup = BeautifulSoup(fetch(url) or "", "html.parser")
        title = key(field(soup, "title"))
        expected = "tercera a 2026" if group == "Único" else "tercera b " + key(group) + " 2026"
        if expected not in title:
            raise ValueError(f"No se pudo confirmar {expected} en 3Division.cl.")
        roster = read_index(root, division)
        # Career::buildRegionalGroups asigna los primeros 14 a la zona norte.
        order = list(roster)
        aliases = {key(alias): folder for folder, name in roster.items() for alias in (folder, name)}
        clubs = {}
        for a in soup.select('table.jsStandings a[href*="/joomsport_team/"]'):
            name = a.get_text(" ", strip=True)
            if name:
                clubs[urljoin(url, a["href"])] = name
        if len(clubs) != 14:
            raise ValueError(f"{division} {group}: se recibieron {len(clubs)} clubes, se esperaban 14.")
        for name in clubs.values():
            folder = aliases.get(key(ALIASES.get(key(name), name)))
            if not folder or (division, folder) in seen:
                raise ValueError(f"Club desconocido o repetido en {division}: {name}")
            if group != "Único" and group != ("Norte" if order.index(folder) < 14 else "Sur"):
                raise ValueError(f"{name} figura en la zona {group} y está en otra zona en teams.txt.")
            seen.add((division, folder))
            players = read_players(root, division, folder)
            generated = sum(p["source"].startswith("generated") for p in players)
            result.append((division, group, name, roster[folder], len(players), generated, url))
    for division in {item[0] for item in TABLES}:
        if set(read_index(root, division)) != {folder for d, folder in seen if d == division}:
            raise ValueError(f"Hay clubes locales sin contrastar en {division}.")
    return result


def run(root, out, fetch):
    """Guardar solo informes. La falta de información externa nunca autoriza una baja."""
    errors, reports = [], {}
    try:
        players = parse_club(fetch(COBRELOA) or "")
        rows = club_rows(root, players)
        print(f"Cobreloa · {len(players)} jugadores en el sitio oficial de 2026.")
        for status, count in Counter(row[0] for row in rows).items():
            print(f"  {status}: {count}")
        reports["Cobreloa.csv"] = (("Comparación", "Nombre oficial", "Dorsal", "Posición oficial",
                                    "País publicado", "Nombre local", "Posición local", "Ficha"), rows)
    except ValueError as exc:
        errors.append(str(exc))
    try:
        rows = standings(root, fetch)
        print("Tercera A y B · 42 clubes verificados y zonas coincidentes. Las tablas no certifican las nóminas de jugadores.")
        reports["Terceras.csv"] = (("División", "Grupo publicado", "Nombre publicado", "Nombre local",
                                     "Jugadores locales", "Generados locales", "Fuente"), rows)
    except ValueError as exc:
        errors.append(str(exc))
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        stage = Path(tmp).resolve()
        for filename, (header, rows) in reports.items():
            with (stage / filename).open("w", newline="", encoding="utf-8-sig") as f:
                writer = csv.writer(f)
                writer.writerow(header)
                writer.writerows(rows)
        status = ["Contraste 2026. Solo consulta, sin instalación.", "Informes actualizados: " +
                  (", ".join(reports) or "ninguno"), "Las Terceras se contrastan solo a nivel de clubes."] + errors
        (stage / "estado.txt").write_text("\n".join(status)+"\n", encoding="utf-8")
        publish(stage, out, [*reports, "estado.txt"])
    for error in errors:
        print("[ERROR]", error)
    print("Informes:", out)
    return int(bool(errors))

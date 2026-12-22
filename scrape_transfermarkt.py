#!/usr/bin/env python3
"""Descarga una vista previa de planteles de Chilean Footballito y compara antes de instalar."""
from __future__ import annotations
import argparse
import csv
import math
import random
import re
import sys
import time
from dataclasses import dataclass
from datetime import date, datetime
from pathlib import Path
from typing import Optional
from urllib.parse import urljoin, urlsplit, urlunsplit

from tools.roster_files import (NA, GAME_DIR, PREVIEW_DIR, club_index, key, safe_folder,
                                validate_local, save_preview, apply_preview, read_index, read_players)
try:
    import requests
    from bs4 import BeautifulSoup
except ImportError:
    requests = None

BASE_TM = "https://www.transfermarkt.com"
LEAGUES_TM = [
    ("primera division", "CLPD", "liga-de-primera"),
    ("primera b", "CL2B", "liga-de-ascenso"),
    ("segunda division", "CHI3", "segunda-division-profesional"),
]
DIVISIONS = [d for d, _, _ in LEAGUES_TM] + ["tercera division a", "tercera division b"]


def season_url(letter, year):
    prefix = "3ra-" if year >= 2026 else ""
    return f"https://enelcamarin.cl/joomsport_season/tercera-division-{letter}-{prefix}tercera-{letter}-{year}/"


def get(url, session, retries=3, timeout=30):
    for attempt in range(retries):
        try:
            response = session.get(url, timeout=timeout)
            if response.status_code == 200:
                try:
                    return response.content.decode("utf-8-sig")
                except UnicodeDecodeError:
                    return response.text
            reason = f"HTTP {response.status_code}"
            if response.status_code < 500 or response.status_code == 520:
                break
        except requests.RequestException as exc:
            reason = str(exc)
        if attempt+1 < retries:
            time.sleep(1.5 * (attempt+1) + random.random())
    print(f"[AVISO] {url} · {reason}", file=sys.stderr)
    return None


# Palabras completas y prioridad al sustantivo en "Central/Defensive Midfield".
POSITIONS = [
    ("ARQ", r"goalkeeper|keeper|portero|arquero|guardameta|arq|gk|por"),
    ("MED", r"midfield(?:er)?|mediocampista|mediocentro|centrocampista|volante|pivote|enganche|interior|medio|holding|cm|dm|am|lm|rm|med"),
    ("DEF", r"defender|defensa|defensor|zaguero|central|(?:centre|center|right|left|full|wing) ?back|lateral|carrilero|cb|rb|lb|rwb|lwb|wb|def"),
    ("DEL", r"forward|striker|delantero|atacante|extremo|punta|mediapunta|nueve|winger|fw|st|cf|ss|rw|lw|del"),
]


def normalize_position(raw):
    text = key(raw)
    for position, pattern in POSITIONS:
        if re.search(r"\b(?:"+pattern+r")\b", text):
            return position
    return NA


def finalize_position(name, pos_raw):
    raw = (pos_raw or "").strip()
    if name and raw.casefold().startswith(name.casefold()):
        raw = raw[len(name):].strip()
    pos = normalize_position(raw)
    # El lector del juego interpreta "def" antes de "mid". Usar el mismo
    # rótulo que sanitize_ligachilena_data.ps1 para el mediocentro defensivo.
    if pos == "MED" and "def" in key(raw):
        raw = "Holding Midfield"
    return pos, raw or NA


def calc_age_from_birthdate(birth: date, today: Optional[date] = None) -> int:
    today = today or date.today()
    years = today.year - birth.year
    if (today.month, today.day) < (birth.month, birth.day):
        years -= 1
    return years

def parse_date_any(s: str) -> Optional[date]:
    """
    Intenta parsear fechas comunes (es/en):
    - 2001-12-31
    - 31/12/2001
    - 31-12-2001
    - 31 Dec 2001 / Dec 31, 2001
    - 31 de diciembre de 2001
    """
    if not s:
        return None
    s = s.strip()

    # ISO
    for fmt in ("%Y-%m-%d", "%d/%m/%Y", "%d-%m-%Y", "%d.%m.%Y"):
        try:
            return datetime.strptime(s, fmt).date()
        except Exception:
            pass

    # Inglés con mes abreviado/completo
    for fmt in ("%d %b %Y", "%d %B %Y", "%b %d, %Y", "%B %d, %Y"):
        try:
            return datetime.strptime(s, fmt).date()
        except Exception:
            pass

    # Español: "31 de diciembre de 2001"
    m = re.search(r"\b(\d{1,2})\s+de\s+([a-zA-Záéíóúñ]+)\s+de\s+(\d{4})\b", s.lower())
    if m:
        day = int(m.group(1))
        mon_name = m.group(2)
        year = int(m.group(3))
        months = {
            "enero": 1, "febrero": 2, "marzo": 3, "abril": 4, "mayo": 5, "junio": 6,
            "julio": 7, "agosto": 8, "septiembre": 9, "setiembre": 9, "octubre": 10,
            "noviembre": 11, "diciembre": 12,
        }
        if mon_name in months:
            try:
                return date(year, months[mon_name], day)
            except Exception:
                return None
    return None


def clean_age(text, season):
    text = text.strip()
    age = re.search(r"\((\d{1,2})\)", text) or re.fullmatch(r"(\d{1,2})(?: años)?", text)
    if age:
        return age[1]
    born = parse_date_any(text)
    if not born:
        return NA
    today = date.today()
    reference = today if season == today.year else date(season, 12, 31)
    return str(calc_age_from_birthdate(born, reference))


def text(node):
    return node.get_text(" ", strip=True) if node else ""


def number(value):
    match = re.fullmatch(r"#?0*([1-9]\d?)", value.strip())
    return match[1] if match else NA


def flags(node):
    values = [img.get("title") or img.get("alt") for img in
              node.select("img.flaggenrahmen, img[src*='/flagge/'], img.flag, img[src*='/flags/']")]
    return " / ".join(dict.fromkeys(v.strip() for v in values if v and v.strip())) or NA


def unique(players):
    seen = {}
    for p in players:
        token = p["player_id"] if p["player_id"] != NA else key(p["name"])
        if token not in seen or list(p.values()).count(NA) < list(seen[token].values()).count(NA):
            seen[token] = p
    return list(seen.values())


def linked(base, href):
    # Conservar ?sid=... para que JoomSport no cambie la temporada del club.
    p = urlsplit(urljoin(base, href))
    if p.scheme not in ("http", "https") or p.hostname != urlsplit(base).hostname:
        raise ValueError("El enlace apunta fuera de la fuente elegida.")
    return urlunsplit((p.scheme, p.netloc, p.path, p.query, ""))


@dataclass
class TeamTM:
    name: str
    startseite_url: str
    verein_id: str
    saison_id: str


def selected_season(soup, season):
    options = soup.select("select[name=saison_id] option")
    for option in options:
        if text(option) == str(season) and option.get("value", "").isdigit():
            return option["value"]
    if options:
        raise ValueError(f"No existe la temporada {season} en el selector de Transfermarkt.")
    return None


def require_season(soup, season, sid):
    expected = selected_season(soup, season)
    active = soup.select_one("select[name=saison_id] option[selected]")
    title = re.search(r"\b(20\d{2})\b", text(soup.title))
    if ((expected and expected != sid) or (active and text(active) != str(season)) or
            (title and int(title[1]) != season) or not (title or active)):
        raise ValueError(f"No se pudo confirmar la temporada {season} en Transfermarkt.")


def discover_tm(code, path, session, season=2026):
    base = f"{BASE_TM}/{path}/startseite/wettbewerb/{code}"
    sid = str(season-1)
    for attempt in range(2):
        html = get(f"{base}/saison_id/{sid}", session)
        if not html:
            return []
        soup = BeautifulSoup(html, "html.parser")
        actual = selected_season(soup, season)
        if actual and actual != sid and not attempt:
            sid = actual
            continue
        break
    require_season(soup, season, sid)
    teams = {}
    table = soup.select_one("table.items")
    if not table:
        return []
    for a in table.select('a[href*="/startseite/verein/"][href*="/saison_id/"]'):
        match = re.search(r"/verein/(\d+)/saison_id/(\d+)", a["href"])
        name = (a.get("title") or text(a)).strip()
        if match and match[2] == sid and name:
            teams.setdefault(match[1], TeamTM(name, linked(BASE_TM, a["href"]), match[1], sid))
    return list(teams.values())


def squad_url_tm(team):
    return team.startseite_url.replace("/startseite/", "/kader/")


def scrape_tm_players(team_squad_url, session, season=2026):
    html = get(team_squad_url, session)
    if not html:
        return []
    soup = BeautifulSoup(html, "html.parser")
    match = re.search(r"/saison_id/(\d+)", team_squad_url)
    require_season(soup, season, match[1] if match else "")
    table = soup.select_one("table.items")
    if not table:
        return []
    headers = [key(text(cell)) for cell in table.select("thead th")]
    age_col = next((i for i, h in enumerate(headers) if h in {"age", "edad", "date of birth age"}), 2)
    players = []
    for row in table.select(":scope > tbody > tr"):
        a = row.select_one('td.hauptlink a[href*="/profil/spieler/"], a.spielprofil_tooltip')
        if not a or not text(a):
            continue
        cells = row.find_all("td", recursive=False)
        shirt = row.select_one(".rueckennummer, .rn_nummer")
        role = text(row.select_one("td.posrela tr:last-child td")) or (shirt.get("title", "") if shirt else "")
        pos, raw = finalize_position(text(a), role or text(row.select_one("td.posrela")))
        age = clean_age(text(cells[age_col]), season) if len(cells)>age_col else NA
        value = text(row.select_one("td.rechts.hauptlink, td.rechts"))
        pid = re.search(r"/spieler/(\d+)", a.get("href", ""))
        players.append(dict(name=text(a), position=pos, position_raw=raw, age=age,
                            number=number(text(shirt)), nationality=flags(row),
                            market_value=value if value not in ("", "-", "–") else NA,
                            source=team_squad_url, player_id="tm:"+pid[1] if pid else NA))
    return unique(players)


def discover_eec(season_url, session, season=2026):
    html = get(season_url, session)
    if not html:
        return []
    soup = BeautifulSoup(html, "html.parser")
    years = re.findall(r"\b20\d{2}\b", text(soup.find("h1")) + " " + text(soup.title))
    if str(season) not in years:
        raise ValueError(f"No se pudo confirmar la temporada {season} en En El Camarín.")
    teams = {}
    for a in soup.select('table a[href*="/joomsport_team/"]'):
        name = (text(a) or a.get("title", "")).strip()
        if name:
            teams.setdefault(linked(season_url, a["href"]), name)
    return [(name, url) for url, name in teams.items()]


def eec_profile(url, session, cache, season):
    if url in cache:
        return cache[url]
    html = get(url, session)
    if not html:
        cache[url] = (NA, NA)
        return cache[url]
    soup = BeautifulSoup(html, "html.parser")
    content = text(soup)
    born = re.search(r"(?:Fecha de nacimiento|Nacimiento|Born|Nacido)\s*[:\-]?\s*"
                     r"(\d{4}-\d\d-\d\d|\d{1,2}[./-]\d{1,2}[./-]\d{4}|"
                     r"\d{1,2} de \w+ de \d{4}|\w+ \d{1,2}, \d{4})", content, re.I)
    age_label = re.search(r"\b(?:Edad|Age)\s*[:\-]?\s*(\d{1,2})\b", content, re.I)
    age = clean_age(born[1], season) if born else NA
    if age == NA and age_label and season == date.today().year:
        age = age_label[1]
    country = NA
    label = soup.find(string=re.compile(r"^\s*(?:Nacionalidad|Nationality|País)\s*:?\s*$", re.I))
    if label:
        cell = label.find_parent(["td", "th", "dt", "strong", "span", "b"])
        value = cell.find_next_sibling() if cell else None
        if value:
            country = text(value) or flags(value)
        elif cell and cell.next_sibling:
            country = str(cell.next_sibling).strip(" :\n") or NA
    cache[url] = (age, country)
    return cache[url]


def scrape_eec_players(team_url, session, cache, season=2026):
    html = get(team_url, session)
    if not html:
        return []
    soup = BeautifulSoup(html, "html.parser")
    players = []
    for row in soup.select("table tr"):
        a = row.select_one('a[href*="/joomsport_player/"]')
        if not a or not text(a):
            continue
        url = linked(team_url, a["href"])
        cells = row.find_all("td", recursive=False)
        cols = [text(cell) for cell in cells]
        role = next((v for v in reversed(cols) if v != text(a) and normalize_position(v) != NA), "")
        pos, raw = finalize_position(text(a), role)
        headings = [key(text(h)) for h in row.find_parent("table").select("thead th")]

        def column(*labels):
            return next((v for h, v in zip(headings, cols) if h in labels and v), "")

        shirt = column("n", "no", "dorsal", "numero", "number", "camiseta")
        if not shirt and cols and (not headings or not headings[0]):
            shirt = cols[0]
        age = clean_age(column("edad", "age", "fecha de nacimiento"), season)
        country = column("nacionalidad", "nationality", "pais") or flags(row)
        if age == NA or country == NA:
            if url not in cache:
                time.sleep(0.4)
            profile_age, profile_country = eec_profile(url, session, cache, season)
            if age == NA:
                age = profile_age
            if country == NA:
                country = profile_country
        players.append(dict(name=text(a), position=pos, position_raw=raw, age=age,
                            number=number(shirt), nationality=country, market_value=NA,
                            source=url, player_id="eec:"+urlsplit(url).path.strip("/").split("/")[-1]))
    return unique(players)


def collect(args, divisions, session):
    result, errors, cache = {}, [], {}
    selected = key(args.team)
    sources = {d:(code, path) for d, code, path in LEAGUES_TM}
    for division in divisions:
        print(f"\n{division.upper()} · {args.season}")
        aliases = club_index(GAME_DIR, division)
        try:
            if division in sources:
                code, path = sources[division]
                teams = [(t.name, squad_url_tm(t), "tm:"+t.verein_id)
                         for t in discover_tm(code, path, session, args.season)]
            else:
                letter = division[-1]
                page = getattr(args, "tercera_"+letter+"_url") or season_url(letter, args.season)
                teams = [(name, url, "") for name, url in discover_eec(page, session, args.season)]
            if not teams:
                raise ValueError("No se detectaron clubes. Comprueba la fuente y la temporada.")
            print(f"Clubes detectados: {len(teams)}")
            result[division] = {}
            for name, url, identifier in teams:
                short = re.sub(r"^(?:cd|csd|club deportivo) ", "", key(name))
                display, folder = (aliases.get(identifier) or aliases.get(key(name)) or
                                   aliases.get(short) or (name, safe_folder(name)))
                if selected and selected not in (key(display), key(folder), key(name), short):
                    continue
                if folder in result[division]:
                    raise ValueError(f"Club duplicado: {folder}")
                if division in sources:
                    players = scrape_tm_players(url, session, args.season)
                else:
                    players = scrape_eec_players(url, session, cache, args.season)
                print(f"  {display} · {len(players)} jugadores")
                if not players:
                    errors.append(f"{display} sin jugadores. No se calcularán bajas.")
                result[division][folder] = (display, players)
                time.sleep(args.sleep)
            if selected and len(result[division]) != 1:
                raise ValueError(f"No se encontró un único club para {args.team}.")
        except ValueError as exc:
            errors.append(f"{division}: {exc}")
    return result, errors


def read_import(source, divisions, team):
    """Revisar planteles corregidos sin volver a pedir las páginas."""
    result, errors = {}, []
    for division in divisions:
        directory = source / division
        if not directory.is_dir():
            errors.append(f"No se encontró {division} en {source}.")
            continue
        if (directory / "teams.txt").is_file():
            clubs = read_index(source, division)
        else:
            clubs = {p.parent.name: p.parent.name for p in sorted(directory.glob("*/players.csv"))}
        aliases = club_index(GAME_DIR, division)
        result[division] = {}
        for folder, name in clubs.items():
            display, target = aliases.get(key(folder)) or aliases.get(key(name)) or (name, folder)
            if team and key(team) not in (key(display), key(folder), key(name), key(target)):
                continue
            if target in result[division]:
                raise ValueError(f"Se repite el equipo {target}.")
            rows = read_players(source, division, folder)
            for player in rows:
                pos, raw = finalize_position(player["name"], player["position_raw"])
                if pos != NA:
                    player["position"], player["position_raw"] = pos, raw
            result[division][target] = display, rows
    return result, errors


def main(argv=None):
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--season", "--temporada", type=int, help="Año visible en la liga. Por defecto 2026.")
    parser.add_argument("--outdir", type=Path, default=PREVIEW_DIR, help="Directorio de vista previa.")
    parser.add_argument("--division", choices=DIVISIONS, action="append", help="Repetible. Por defecto las cinco.")
    parser.add_argument("--team", "--equipo", help="Solo un equipo de la división seleccionada.")
    parser.add_argument("--sleep", type=float, default=1.2, help="Segundos de pausa entre equipos.")
    parser.add_argument("--tercera-a-url")
    parser.add_argument("--tercera-b-url")
    parser.add_argument("--write-json", action="store_true")
    parser.add_argument("--write-txt", action="store_true")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--contrastar", action="store_true",
                      help="Consultar el plantel oficial de Cobreloa y los clubes de Tercera A y B de 2026. Solo informes.")
    mode.add_argument("--check-local", action="store_true", help="Validar las plantillas activas sin conexión.")
    mode.add_argument("--apply", action="store_true", help="Instalar la vista previa con respaldo y sin descargar.")
    mode.add_argument("--from-dir", type=Path, help="Comparar CSV locales de una carpeta de liga sin descargar.")
    args = parser.parse_args(argv)
    if args.season is not None and not 1900 <= args.season <= 2099:
        parser.error("Temporada fuera de rango.")
    if not math.isfinite(args.sleep) or args.sleep < 0:
        parser.error("La pausa debe ser positiva o cero.")
    divisions = list(dict.fromkeys(args.division or DIVISIONS))
    if args.team and (len(divisions) != 1 or not key(args.team) or args.check_local):
        parser.error("--team necesita una sola --division y se usa al descargar.")
    try:
        if args.check_local:
            return validate_local(GAME_DIR, divisions)
        out = args.outdir.resolve()
        for base in (GAME_DIR.resolve(), (GAME_DIR.parents[1]/"saves").resolve()):
            if out == base or base in out.parents or out in base.parents:
                parser.error("Usa una carpeta separada de data/LigaChilena y saves para --outdir.")
        if args.contrastar:
            if args.team or args.division or args.season not in (None, 2026):
                parser.error("--contrastar comprueba conjuntamente Cobreloa y las dos Terceras de 2026.")
            if requests is None:
                parser.error("Faltan requests o beautifulsoup4. En Windows usa actualizar_planteles.bat.")
            from tools.roster_crosscheck import run
            with requests.Session() as session:
                def fetch(url):
                    time.sleep(args.sleep)
                    return get(url, session)
                return run(GAME_DIR, out / "contraste-2026", fetch)
        if args.apply:
            if args.team or args.division:
                parser.error("--apply instala exactamente los clubes del informe previo.")
            return apply_preview(GAME_DIR, out, DIVISIONS, args.season)
        args.season = args.season or 2026
        if args.from_dir:
            source = args.from_dir.resolve()
            if source == out or source in out.parents or out in source.parents:
                parser.error("Usa carpetas separadas para --from-dir y --outdir.")
            result, errors = read_import(source, divisions, args.team)
        else:
            if requests is None:
                parser.error("Faltan requests o beautifulsoup4. En Windows usa actualizar_planteles.bat.")
            with requests.Session() as session:
                result, errors = collect(args, divisions, session)
        return save_preview(GAME_DIR, out, result, errors, args.season,
                            bool(args.team), args.write_json, args.write_txt)
    except (OSError, ValueError, csv.Error, KeyError, TypeError) as exc:
        print(f"[ERROR] {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())

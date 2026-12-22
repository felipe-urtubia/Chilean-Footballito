"""Comparación, validación e instalación local de las plantillas de Chilean Footballito."""
from __future__ import annotations

import csv
import hashlib
import json
import os
import re
import shutil
import tempfile
import unicodedata
from collections import Counter
from datetime import datetime
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GAME_DIR = ROOT / "data" / "LigaChilena"
PREVIEW_DIR = ROOT / "LigaChilena"
NA = "N/A"
# El lector de C++ usa los índices de las siete primeras columnas.
OUT_FIELDS = ["name", "position", "position_raw", "age", "number", "market_value", "source",
              "nationality", "player_id"]


def key(text):
    text = unicodedata.normalize("NFKD", (text or "").casefold())
    return " ".join(re.findall(r"[a-z0-9]+", "".join(c for c in text if not unicodedata.combining(c))))


def safe_folder(name):
    name = " ".join(name.split())
    folder = re.sub(r'[\\/:*?"<>|]', "-", name).rstrip(". ")
    if (not key(folder) or folder.startswith("#") or
            re.fullmatch(r"(con|prn|aux|nul|com\d|lpt\d)(\..*)?", folder, re.I)):
        raise ValueError(f"Nombre de club no válido: {name!r}")
    return folder


def location(root, *parts):
    path = root.joinpath(*parts)
    if root.resolve() not in path.resolve().parents or path.resolve() != path.absolute():
        raise ValueError(f"Ruta externa o redirigida: {path}")
    return path


def read_index(root, division):
    path = location(root, division, "teams.txt")
    teams = {}
    for line in path.read_text(encoding="utf-8-sig").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        display, _, alias = line.partition("|")
        folder = (alias or display).strip()
        if not display.strip() or safe_folder(folder) != folder or key(folder) in {key(t) for t in teams}:
            raise ValueError(f"Entrada inválida o repetida en {path}: {line}")
        teams[folder] = display.strip()
    return teams


def read_players(root, division, folder):
    path = location(root, division, folder, "players.csv")
    with path.open(encoding="utf-8-sig", newline="") as f:
        reader = csv.DictReader(f)
        if (reader.fieldnames or [])[:7] != OUT_FIELDS[:7]:
            raise ValueError(f"Cabecera de plantilla incompatible en {path}")
        return [{col: (row.get(col) or NA).strip() for col in OUT_FIELDS} for row in reader]


def club_index(root, division):
    aliases = {}
    for folder, display in read_index(root, division).items():
        for alias in (folder, display):
            aliases[key(alias)] = display, folder
        sources = Counter()
        for row in read_players(root, division, folder):
            match = re.search(r"/verein/(\d+)", row["source"])
            if match:
                sources[match[1]] += 1
        if sources:
            token = "tm:" + sources.most_common(1)[0][0]
            if token in aliases:
                raise ValueError(f"Identificador ambiguo de equipo: {token}")
            aliases[token] = display, folder
    return aliases


def rules(root):
    with (root / "competition_rules.csv").open(encoding="utf-8-sig", newline="") as f:
        return {row["id"]: (int(row["expected_team_count"]), int(row["max_squad_size"]))
                for row in csv.DictReader(f)}


def validate(rows, maximum=0):
    errors, warnings = [], []
    if len(rows) < 15 or maximum and len(rows) > maximum:
        errors.append(f"Tamaño de plantilla no válido ({len(rows)})")
    elif not 18 <= len(rows) <= 30:
        warnings.append(f"Revisar tamaño de plantilla ({len(rows)})")
    names, ids, numbers, positions = set(), set(), set(), Counter()
    for row in rows:
        name, pid, num, pos = (row[col] for col in ("name", "player_id", "number", "position"))
        if not key(name) or name == NA or key(name) in names or (pid != NA and pid in ids):
            errors.append(f"Nombre o identidad inválida o repetida: {name}")
        names.add(key(name))
        ids.add(pid)
        if any("\n" in value or "\r" in value or "\ufffd" in value for value in row.values()):
            errors.append(f"Texto ilegible o partido en varias líneas: {name}")
        if pos not in ("ARQ", "DEF", "MED", "DEL"):
            errors.append(f"Posición sin reconocer: {name}")
        positions[pos] += 1
        raw = key(row["position_raw"])
        if pos == "DEF":
            if re.search(r"\b(centre back|center back|central|zaguero|cb)\b", raw):
                positions["central"] += 1
            elif re.search(r"\b(left back|right back|full ?back|wing back|lateral|carrilero|[lr]w?b)\b", raw):
                positions["lateral"] += 1
        if not re.fullmatch(r"[0-9]{2}", row["age"]) or not 15 <= int(row["age"]) <= 45:
            errors.append(f"Edad ausente o fuera de 15 a 45 años: {name}")
        if num != NA:
            if not re.fullmatch("[1-9][0-9]?", num):
                errors.append(f"Dorsal no válido: {name} ({num})")
            elif num in numbers:
                warnings.append(f"Dorsal repetido: {num}")
            numbers.add(num)
    for role, minimum in (("ARQ", 2), ("central", 3), ("lateral", 2), ("MED", 3), ("DEL", 2)):
        if positions[role] < minimum:
            errors.append(f"{role}: {positions[role]} de {minimum} requeridos")
    return errors, warnings


def validate_local(root, divisions):
    configs = rules(root)
    total = clubs = 0
    errors = []
    for division in divisions:
        teams = read_index(root, division)
        expected, maximum = configs[division]
        if len(teams) != expected:
            errors.append(f"{division}: {len(teams)} clubes de {expected}")
        for folder, display in teams.items():
            rows = read_players(root, division, folder)
            issues, warnings = validate(rows, maximum)
            for message in warnings:
                print(f"[AVISO] {display} · {message}")
            errors.extend(f"{display} · {e}" for e in issues)
            total += len(rows)
            clubs += 1
    for error in errors:
        print("[ERROR]", error)
    print(f"{clubs} clubes · {total} jugadores · {len(errors)} errores")
    return int(bool(errors))


def write_outputs(team_dir, players, write_json=False, write_txt=False):
    team_dir = Path(team_dir)
    team_dir.mkdir(parents=True, exist_ok=True)
    with (team_dir / "players.csv").open("w", encoding="utf-8", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=OUT_FIELDS, restval=NA)
        writer.writeheader()
        writer.writerows(players)
    if write_json:
        (team_dir / "players.json").write_text(json.dumps(players, ensure_ascii=False, indent=2), encoding="utf-8")
    if write_txt:
        with (team_dir / "players.txt").open("w", encoding="utf-8") as f:
            for p in players:
                f.write(f"- {p['name']} | {p['position']} ({p['position_raw']}) | Edad: {p['age']} | "
                        f"Nº: {p['number']} | Valor: {p['market_value']} | Nacionalidad: {p['nationality']}\n")


def compare(old, new):
    """Comparar por identificador y, para CSV antiguos, por nombre normalizado."""
    pending = {key(p["name"]): p for p in old}
    ids = {p["player_id"]: key(p["name"]) for p in old if p["player_id"] != NA}
    for p in new:
        token = ids.get(p["player_id"], key(p["name"]))
        before = pending.get(token)
        if before and NA not in (before["player_id"], p["player_id"]) and before["player_id"] != p["player_id"]:
            before = None
        if not before:
            yield "alta", p["name"], ""
            continue
        del pending[token]
        # Si la fuente omite un dato conocido no se borra. La edad sí depende de la temporada.
        for col in ("number", "nationality", "market_value", "player_id"):
            if p[col] == NA:
                p[col] = before[col]
        if p["position"] == NA:
            p["position"], p["position_raw"] = before["position"], before["position_raw"]
        elif p["position"] == before["position"] == "DEF" and key(p["position_raw"]) in ("def", "defensa", "defender"):
            p["position_raw"] = before["position_raw"]
        changed = [f"{col}: {before[col]} → {p[col]}" for col in
                   ("name", "age", "position", "number", "market_value", "nationality") if p[col] != before[col]]
        if changed:
            yield "cambio", p["name"], " | ".join(changed)
    for p in pending.values():
        kind = "baja" if not p["source"].startswith("generated") else "baja generada"
        yield kind, p["name"], ""


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest() if path.is_file() else None


def timestamp():
    return datetime.now().strftime("%Y%m%d-%H%M%S-%f")


def replace_from_stage(source, target):
    # En Windows el archivo movido conserva los permisos privados de TemporaryDirectory.
    # Crearlo junto al destino permite que herede los permisos de la carpeta del juego.
    if os.name != "nt":
        os.replace(source, target)
        return
    with tempfile.NamedTemporaryFile(dir=target.parent, delete=False) as temp:
        pending = Path(temp.name)
    try:
        shutil.copyfile(source, pending)
        if digest(pending) != digest(source):
            raise OSError(f"Copia incompleta: {target}")
        os.replace(pending, target)
    finally:
        pending.unlink(missing_ok=True)


def publish(stage, dest, files):
    """Respaldar todos los archivos antes del primer reemplazo y revertir si falla."""
    changed = []
    for rel in files:
        source = location(stage, rel)
        target = location(dest, rel)
        if not source.is_file():
            raise ValueError(f"Falta {rel}")
        if digest(source) != digest(target):
            changed.append((source, target, rel))
    backup = dest.parent / (dest.name + "_respaldos") / timestamp()
    if backup.parent.resolve() != backup.parent.absolute():
        raise ValueError("El directorio de respaldos está redirigido.")
    saved = {}
    for _, target, rel in changed:
        if target.exists():
            old = backup / rel
            old.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(target, old)
            if digest(target) != digest(old):
                raise OSError(f"Respaldo incorrecto: {target}")
            saved[rel] = old
    if saved:
        print("Respaldo:", backup)
    applied = []
    try:
        for source, target, rel in changed:
            target.parent.mkdir(parents=True, exist_ok=True)
            replace_from_stage(source, target)
            applied.append((target, rel))
    except OSError:
        for target, rel in reversed(applied):
            if rel in saved:
                shutil.copy2(saved[rel], target)
            else:
                target.unlink()
        raise
    return len(applied)


def save_preview(root, out, result, errors, season, single, write_json=False, write_txt=False):
    configs = rules(root)
    warnings, changes, files, indexes = [], [], [], {}
    player_ids = {}
    report = {"temporada": season, "equipo_unico": single, "clubes": {}, "errores": errors,
              "avisos": warnings, "base": {}, "archivos": {}}
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent) as temp:
        stage = Path(temp).resolve()
        for division, clubs in result.items():
            expected, maximum = configs[division]
            old = read_index(root, division)
            indexes[division] = f"{division}/teams.txt"
            report["clubes"][division] = list(clubs)
            if single:
                if len(clubs) != 1 or not set(clubs).issubset(old):
                    errors.append(f"{division}: el equipo debe estar activo en teams.txt.")
            elif len(clubs) != expected:
                errors.append(f"{division}: se esperaban {expected} clubes y se recibieron {len(clubs)}.")
            if len({key(name) for name in clubs}) != len(clubs):
                errors.append(f"{division}: hay clubes duplicados.")
            for folder, (name, rows) in clubs.items():
                if safe_folder(folder) != folder or any(c in name for c in "|\n\r") or name.startswith("#"):
                    raise ValueError(f"Club no válido: {name!r}")
                if not rows:
                    errors.append(f"{name}: plantilla vacía.")
                    continue
                previous = read_players(root, division, folder) if folder in old else []
                for kind, player, detail in compare(previous, rows):
                    changes.append((division, name, kind, player, detail))
                issues, notes = validate(rows, maximum)
                errors.extend(f"{name} · {issue}" for issue in issues)
                warnings.extend(f"{name} · {note}" for note in notes)
                for p in rows:
                    pid = p["player_id"]
                    if pid != NA and pid in player_ids:
                        errors.append(f"{p['name']} aparece en {name} y {player_ids[pid]}.")
                    player_ids[pid] = name
                team_dir = location(stage, division, folder)
                write_outputs(team_dir, rows, write_json, write_txt)
                files.extend(p.relative_to(stage).as_posix() for p in sorted(team_dir.iterdir()))
            if not single and clubs:
                index = stage / indexes[division]
                index.parent.mkdir(exist_ok=True)
                if set(clubs) == set(old):
                    shutil.copyfile(root / indexes[division], index)
                else:
                    lines = [f"# teams.txt - Temporada {season}"]
                    for folder, (display, _) in sorted(clubs.items()):
                        lines.append(display if folder == display else f"{display}|{folder}")
                        if folder not in old:
                            changes.append((division, display, "club incorporado", "", ""))
                    for folder in sorted(set(old) - set(clubs)):
                        changes.append((division, old[folder], "club ausente", "", "Revisar división"))
                    index.write_text("\n".join(lines)+"\n", encoding="utf-8")
                files.append(indexes[division])
        if not result or not any(result.values()):
            errors.append("No se recibió ninguna plantilla.")
        report["resumen"] = dict(Counter(row[2] for row in changes))
        report["base"] = {rel: digest(location(root, rel)) for rel in
                          sorted(set(files) | set(indexes.values()) | {"competition_rules.csv"})}
        report["archivos"] = {rel: digest(stage/rel) for rel in files}
        with (stage / "cambios.csv").open("w", newline="", encoding="utf-8-sig") as f:
            writer = csv.writer(f)
            writer.writerow(("división", "club", "tipo", "jugador", "detalle"))
            writer.writerows(changes)
        # Las descargas incompletas son consultables pero no sustituyen una plantilla válida.
        if errors:
            folder = "incompletas/" + timestamp()
            report["descarga_incompleta"] = folder
            for rel in files:
                moved = stage / folder / rel
                moved.parent.mkdir(parents=True, exist_ok=True)
                (stage / rel).replace(moved)
            files = [folder + "/" + rel for rel in files]
        (stage / "informe.json").write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf-8")
        publish(stage, out, files + ["cambios.csv", "informe.json"])
    print("Informe:", out / "informe.json")
    print("Comparación:", out / "cambios.csv", report["resumen"])
    for error in errors[:10]:
        print("[ERROR]", error)
    print(f"{len(errors)} errores · {len(warnings)} avisos")
    if errors:
        print("Descarga incompleta. Instalación bloqueada.")
        return 1
    print("Vista previa lista. Revisa los cambios antes de usar --apply.")
    return 0


def apply_preview(root, out, divisions, season=None):
    report = json.loads(location(out, "informe.json").read_text(encoding="utf-8"))
    if report["errores"] or not report["clubes"] or not report["archivos"]:
        raise ValueError("La última descarga no es válida. Corrige la fuente antes de instalar.")
    if season is not None and report["temporada"] != season:
        raise ValueError("La temporada indicada no coincide con la vista previa.")
    configs = rules(root)
    files = set()
    required = {"competition_rules.csv"}
    single = report["equipo_unico"]
    for division, folders in report["clubes"].items():
        if division not in divisions:
            raise ValueError("División desconocida.")
        expected, maximum = configs[division]
        required.add(f"{division}/teams.txt")
        if single:
            if len(folders) != 1 or not set(folders).issubset(read_index(root, division)):
                raise ValueError("El equipo elegido ya no está activo.")
        else:
            if len(folders) != expected or set(folders) != set(read_index(out, division)):
                raise ValueError("Listado de clubes incompleto.")
            files.add(f"{division}/teams.txt")
        for folder in folders:
            if safe_folder(folder) != folder:
                raise ValueError("Carpeta no válida.")
            issues, _ = validate(read_players(out, division, folder), maximum)
            if issues:
                raise ValueError(f"{folder}: {issues[0]}")
            files.add(f"{division}/{folder}/players.csv")
            for ext in ("json", "txt"):
                optional = f"{division}/{folder}/players.{ext}"
                if optional in report["archivos"]:
                    files.add(optional)
    if files != set(report["archivos"]) or files | required != set(report["base"]):
        raise ValueError("El informe no corresponde a los archivos seleccionados.")
    for rel, expected in report["base"].items():
        if digest(location(root, rel)) != expected:
            raise ValueError(f"El juego cambió desde la comparación: {rel}. Genera una nueva vista previa.")
    with tempfile.TemporaryDirectory(dir=root.parent) as temp:
        stage = Path(temp).resolve()
        for rel in sorted(files):
            copy = location(stage, rel)
            copy.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(location(out, rel), copy)
            if digest(copy) != report["archivos"][rel]:
                raise ValueError(f"Vista previa modificada: {rel}. Genera una nueva comparación.")
        count = publish(stage, root, sorted(files))
    print(f"Temporada {report['temporada']} · {count} archivos actualizados. Partidas guardadas sin cambios.")
    return 0

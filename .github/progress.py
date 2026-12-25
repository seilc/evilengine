#!/usr/bin/env python3
"""Print a Discord message (JSON payload) with the whole tree's, each game's, and each SDK library's progress.

Usage:
    progress.py CUR_DIR [PREV_DIR]
    progress.py --badges OUT_DIR CUR_DIR

Each directory holds <GAME>-<VERSION>-<CONFIG>_report/report.json, as downloaded from the Build workflow's artifacts.
An older run's reports keep their older names (LEGACY).

Every byte and file count in the first 2 lines sums every build, each build's copy of a file counted, as its bytes
and as a file.
Files without code are left out.
A complete file counts as fully matched, and a percentage reads 100.00% only when all of its code is matched.
The first line is every game together. It shows:
- the number of games
- the code merged (objdiff's fuzzy_match_percent), as fuzzy-matched code over all code
- the merged and total bytes, then the merged and total files
- the change in each since PREV_DIR, next to its own count, when it moved
- a 🎉 when the percentage passed a multiple of 10% since PREV_DIR
- the number of builds summed
It starts like `EvilEngine has 3 games **100.00%** merged (+12.06%) 🎉`, and the counts follow in a code span.
The second line lists each game's percentage, oldest first, the names in bold, with its change and the same 🎉.
It reads like `**Incredibles** 100.00% (+23.94%) 🎉 · **RotU** 100.00% · **Rat** 100.00%`.
The third line lists each SDK library's percentage the same way, summed over every build.
It reads like `SDK: **RenderWare** 13.55% (+13.55%) 🎉 · **Dolphin** 29.41%`.
A change is shown only when every build that a line sums has a PREV_DIR report.
A line follows for each build new since PREV_DIR, which had no report there while the others did.
It reads like `Added **RotU EU** (GIQX78) · 430 / 430 files matched`, counting the files with code.

A game's Game units are those in the game category, plus those under its source folder (ROOTS).
A version other than Rat's lists only its completed objects in configure.py, so its other units reach the report
without a category.
The SDK files are the units of the libraries in LIBRARIES, which are the ones being decompiled.

With PREV_DIR, the Game and SDK files whose match changed in any version come next.
Each is tagged with its game, plus its builds when only some of that game's builds changed.
A file not yet complete also lists its changed functions.

Newly matched files come first, then rising ones, then falling ones, each group sorted by bytes changed, biggest first.
More than COLLAPSE functions of one file now at 100.00% become one count line.
The message stops after the last whole file that fits in MAX_CONTENT, with a count of the files left out.
Nothing is printed when nothing changed since PREV_DIR.

The line naming who pushed what reads these optional environment variables:
- PUSHER, the GitHub login
- REPO, as owner/name
- HEAD_SHA and PREV_SHA
- COMMITS, the number of commits pushed

With --badges, it writes a shields.io endpoint badge for each game and library instead, with its percentage from the
second or third line.
Each goes to OUT_DIR/<name>.json (`incredibles.json`, `rotu.json`, `rat.json`, `renderware.json`, `dolphin.json`).
They are published to GitHub Pages with treemap.py's image, for the README.
"""
import json
import os
import sys
from pathlib import Path

# newest game first, while the post and treemap.py list them the other way round, oldest first
GAMES = {"Rat": ["RAT-PROTO-DEBUG", "RAT-PROTO-RELEASE", "RAT-PROTO-MASTERDEBUG", "RAT-PROTO-MASTER"],
         "RotU": ["ROTU-US-MASTER", "ROTU-EU-MASTER", "ROTU-JP-MASTER"],
         "Incredibles": ["INCREDIBLES-US-MASTER", "INCREDIBLES-FR-MASTER", "INCREDIBLES-EU-MASTER",
                         "INCREDIBLES-DE-MASTER", "INCREDIBLES-JP-MASTER", "INCREDIBLES-SEP13-MASTER",
                         "INCREDIBLES-SEP12-MASTER", "INCREDIBLES-JUL19-MASTER"]}
# each game's source folder in the unit names (configure.py's game_root)
ROOTS = {"Rat": "rt", "RotU": "in2", "Incredibles": "in"}
VERSIONS = [ver for vers in GAMES.values() for ver in vers]
GAME_OF = {ver: game for game, vers in GAMES.items() for ver in vers}
USERNAME = "EvilEngine"
TOTAL = "EvilEngine"  # the name of the first line, every game together
SHARED = "Shared engine"
CATEGORY = "game"
LIBRARIES = {"rwsdk": "RenderWare", "dolphin": "Dolphin"}  # the SDK libraries counted, by the folder of their units
MEASURES = ("fuzzy_code", "matched_code", "total_code", "files", "matched_files")
ABBREVS = {"RAT-PROTO-DEBUG": "D", "RAT-PROTO-RELEASE": "R", "RAT-PROTO-MASTERDEBUG": "MD", "RAT-PROTO-MASTER": "M",
           "ROTU-US-MASTER": "US", "ROTU-EU-MASTER": "EU", "ROTU-JP-MASTER": "JP",
           "INCREDIBLES-US-MASTER": "US", "INCREDIBLES-FR-MASTER": "FR", "INCREDIBLES-EU-MASTER": "EU",
           "INCREDIBLES-DE-MASTER": "DE", "INCREDIBLES-JP-MASTER": "JP", "INCREDIBLES-SEP13-MASTER": "SEP13",
           "INCREDIBLES-SEP12-MASTER": "SEP12", "INCREDIBLES-JUL19-MASTER": "JUL19"}
DISCS = {"RAT-PROTO-DEBUG": "RELSAB", "RAT-PROTO-RELEASE": "RELSAB", "RAT-PROTO-MASTERDEBUG": "RELSAB",
         "RAT-PROTO-MASTER": "RELSAB", "ROTU-US-MASTER": "GIQE78", "ROTU-EU-MASTER": "GIQX78",
         "ROTU-JP-MASTER": "GIQJ8P", "INCREDIBLES-US-MASTER": "GICE78", "INCREDIBLES-FR-MASTER": "GICF78",
         "INCREDIBLES-EU-MASTER": "GICP78", "INCREDIBLES-DE-MASTER": "GICD78", "INCREDIBLES-JP-MASTER": "GICJG9",
         "INCREDIBLES-SEP13-MASTER": "GICJ78_20040913", "INCREDIBLES-SEP12-MASTER": "GICE78_20040912",
         "INCREDIBLES-JUL19-MASTER": "GICE78_20040719"}  # for the Added line
# a previous run's reports under their older artifact names, in this order:
# - GAME-CONFIG, from before the version axis
# - the names from before game and config were two axes
# - RotU's Europe version before it was renamed from PAL to EU
LEGACY = {"RAT-PROTO-DEBUG": ["RAT-DEBUG", "RAT_DEBUG"], "RAT-PROTO-RELEASE": ["RAT-RELEASE", "RAT_RELEASE"],
          "RAT-PROTO-MASTERDEBUG": ["RAT-MASTERDEBUG", "RAT_MASTERDEBUG"],
          "RAT-PROTO-MASTER": ["RAT-MASTER", "RAT_MASTER"], "ROTU-US-MASTER": ["ROTU-MASTER", "ROTU"],
          "ROTU-EU-MASTER": ["ROTU-PAL-MASTER"]}


def report_path(d, ver):
    """d's report.json of ver, under its current or a legacy artifact name."""
    paths = [Path(d) / f"{name}_report" / "report.json" for name in [ver, *LEGACY.get(ver, [])]]
    return next((p for p in paths if p.exists()), paths[0])
MAX_CONTENT = 1000  # kept short (Discord's own limit is 2000)
COLLAPSE = 3  # more functions of one file now at 100.00% than this become one count line
BADGE_COLORS = ("3987e5", "1fa84f")  # treemap.py's PARTIAL and MATCHED
LIBRARY_LABEL = "6a4fa3"  # the label's background on a library's badge


def func_name(name):
    """A demangled name without its argument list."""
    if name.endswith(" const"):
        name = name[:-len(" const")]
    if not name.endswith(")"):
        return name
    depth = 0
    for i in range(len(name) - 1, -1, -1):
        depth += {")": 1, "(": -1}.get(name[i], 0)
        if depth == 0:
            return name[:i]
    return name


def is_game(unit, ver):
    """A Game unit of ver's game, in the game category or under the game's source folder."""
    return (CATEGORY in unit.get("metadata", {}).get("progress_categories", [])
            or unit["name"].split("/")[1:2] == [ROOTS[GAME_OF[ver]]])


def library_of(unit):
    """The library's name for a unit of one in LIBRARIES, else None."""
    return LIBRARIES.get(unit["name"].split("/")[1]) if "/" in unit["name"] else None


def load(d, ver):
    """{unit path: unit} of ver's Game and SDK files, or None without a report or any."""
    p = report_path(d, ver)
    if not p.exists():
        return None
    r = json.loads(p.read_text())
    units = {}
    for u in r.get("units", []):
        library = library_of(u)
        if not library and not is_game(u, ver):
            continue
        meta = u.get("metadata", {})
        key = u["name"].split("/", 1)[-1]  # without the build's prefix (main/)
        um = u.get("measures", {})
        complete, size = bool(meta.get("complete")), int(um.get("total_code", 0))
        # objdiff can put a complete file a little under 100%
        fuzzy = 100.0 if complete else float(um.get("fuzzy_match_percent") or 0.0)
        units[key] = {"name": Path(meta.get("source_path") or key).name, "library": library, "complete": complete,
                      "fuzzy": fuzzy, "size": size, "matched": size if complete else int(um.get("matched_code") or 0),
                      "functions": int(um.get("total_functions", 0)),
                      "funcs": {f["name"]: (f.get("metadata", {}).get("demangled_name") or f["name"],
                                            float(f.get("fuzzy_match_percent") or 0.0), int(f["size"]))
                                for f in u.get("functions", [])}}
    return units or None


def fuzzy_code(units):
    """The fuzzy-matched bytes of each part of load()'s units, the game as None."""
    parts = {}
    for u in units.values():
        parts[u["library"]] = parts.get(u["library"], 0.0) + u["size"] * u["fuzzy"] / 100
    return {part: round(size) for part, size in parts.items()}


def file_name(key):
    """A unit's file name, which decides whether games share it: a file renamed between games is two files."""
    return key.split("/")[-1]


def games_of(sizes):
    """{file name: the games with code in it}, from {version: {unit key: code bytes}}."""
    games = {}
    for ver, units in sizes.items():
        for key, size in units.items():
            if size:
                games.setdefault(file_name(key), set()).add(GAME_OF[ver])
    return games


def summed(d):
    """({line name: MEASURES}, the versions with a report) for the post's first 3 lines and treemap.py's panels.
    The names are TOTAL, each game, "Shared engine", each "<game>-specific", and each library, the games oldest first.
    A library's files count only for the library.
    Every version's copy of a file with code counts, as its bytes and as a file."""
    loaded = {ver: load(d, ver) for ver in VERSIONS}
    loaded = {ver: units for ver, units in loaded.items() if units}
    shared = games_of({ver: {key: u["size"] for key, u in units.items() if not u["library"]}
                       for ver, units in loaded.items()})
    games = list(reversed(GAMES))
    out = {name: dict.fromkeys(MEASURES, 0)
           for name in [TOTAL, *games, SHARED, *(f"{game}-specific" for game in games), *LIBRARIES.values()]}
    for ver, units in loaded.items():
        game = GAME_OF[ver]
        for key, u in units.items():
            if not u["size"]:
                continue
            if u["library"]:
                names = [u["library"]]
            else:
                names = [TOTAL, game, SHARED if len(shared[file_name(key)]) > 1 else f"{game}-specific"]
            for name in names:
                out[name]["fuzzy_code"] += u["size"] * u["fuzzy"] / 100
                out[name]["matched_code"] += u["matched"]
                out[name]["total_code"] += u["size"]
                out[name]["files"] += 1
                out[name]["matched_files"] += u["complete"]
    for line in out.values():
        line["fuzzy_code"] = round(line["fuzzy_code"])
    return out, set(loaded)


def pct(m):
    """The fuzzy-matched share of the code, never rounded up to 100.00% while some of it isn't matched."""
    if not m["total_code"]:
        return 0.0
    percent = 100.0 * m["fuzzy_code"] / m["total_code"]
    return percent if m["matched_code"] == m["total_code"] else min(percent, 99.99)


def pct_change(cur, prev):
    """(percentage, its change since prev, the fuzzy-matched bytes gained, " 🎉" when it passed a multiple of 10%).
    Without prev, or when the fuzzy-matched code didn't move, the change is None and the 🎉 is empty."""
    cur_pct = pct(cur)
    if not prev or cur["fuzzy_code"] == prev["fuzzy_code"]:
        return cur_pct, None, 0, ""
    prev_pct = pct(prev)
    party = " 🎉" if round(cur_pct, 2) // 10 > round(prev_pct, 2) // 10 else ""
    return cur_pct, cur_pct - prev_pct, cur["fuzzy_code"] - prev["fuzzy_code"], party


def percent_text(percent):
    """A percentage as text, never rounded up to 100.00%."""
    return f"{percent if percent == 100 else min(percent, 99.99):.2f}"


def step(name, before, after, prev_size, size):
    """OK's `name -> (+pct%, +bytes) -> pct%`, bytes as the fuzzy-matched share of the code."""
    gained = round(size * after / 100) - round(prev_size * before / 100)
    return f"`{name} -> ({after - before:+.2f}%, {gained:+,}) -> {percent_text(after)}%`"


def unit_change(p, c):
    """(rank, bytes changed, line, function lines) for a unit whose match changed, else None."""
    p = p or {"fuzzy": 0.0, "size": c["size"], "complete": False, "funcs": {}}
    label = f" matched, {c['functions']} function{'s' if c['functions'] != 1 else ''}" if c["complete"] and not p["complete"] else \
        " unmatched" if p["complete"] and not c["complete"] else ""
    if percent_text(p["fuzzy"]) == percent_text(c["fuzzy"]) and not label:
        return None
    funcs = []
    if not c["complete"]:
        for key, (name, after, size) in c["funcs"].items():
            _, before, prev_size = p["funcs"].get(key, (name, 0.0, size))
            if percent_text(before) != percent_text(after):
                funcs.append((name, before, after, prev_size, size))
    done = sum(1 for f in funcs if f[2] == 100)
    if done > COLLAPSE:
        funcs = [f for f in funcs if f[2] != 100]
    short = [func_name(f[0]) for f in funcs]
    funcs = ["- " + step(s if short.count(s) == 1 else f[0], *f[1:]) for s, f in zip(short, funcs)]
    if done > COLLAPSE:
        funcs.append(f"- {'and ' if funcs else ''}{done} functions now at 100.00%")
    rank = 0 if c["complete"] and not p["complete"] else 2 if p["complete"] else 1 if c["fuzzy"] >= p["fuzzy"] else 2
    gained = round(c["size"] * c["fuzzy"] / 100) - round(p["size"] * p["fuzzy"] / 100)
    return rank, gained, step(c["name"], p["fuzzy"], c["fuzzy"], p["size"], c["size"]) + label, funcs


def contributor():
    env = os.environ.get
    repo, head, prev, pusher = env("REPO"), env("HEAD_SHA"), env("PREV_SHA"), env("PUSHER")
    if not (repo and head):
        return "Changes:"
    url = f"https://github.com/{repo}"
    commits = int(env("COMMITS")) if (env("COMMITS") or "").isdigit() else 0
    if prev and commits != 1:
        ref = f"[{prev[:7]}..{head[:7]}](<{url}/compare/{prev}...{head}>)" + (f" ({commits} commits)" if commits else "")
    else:
        ref = f"[{head[:7]}](<{url}/commit/{head}>)"
    if not pusher:
        return f"Changes in {ref}:"
    return f"[{pusher}](<https://github.com/{pusher}>) just contributed the following in {ref}:"


def badges(out_dir, cur_dir):
    """Write OUT_DIR/<game>.json for each game, and OUT_DIR/<library>.json for each of LIBRARIES.
    Each badge holds the percentage from the post's second or third line, labeled with the game's or library's name.
    """
    Path(out_dir).mkdir(parents=True, exist_ok=True)
    lines = summed(cur_dir)[0]
    for name in [*reversed(GAMES), *LIBRARIES.values()]:
        cur_pct = f"{pct(lines[name]):.2f}"
        badge = {"schemaVersion": 1, "label": name, "message": f"{cur_pct}%",
                 "color": BADGE_COLORS[cur_pct == "100.00"]}
        if name in LIBRARIES.values():
            badge["labelColor"] = LIBRARY_LABEL
        (Path(out_dir) / f"{name.lower().replace(' ', '-')}.json").write_text(json.dumps(badge) + "\n")


def main():
    args = sys.argv[1:]
    if args[0] == "--badges":
        badges(args[1], args[2])
        return
    cur_dir, prev_dir = args[0], (args[1] if len(args) > 1 else None)
    rows = []
    changes = {}
    changed = False
    for ver in VERSIONS:
        cur = load(cur_dir, ver)
        if cur is None:
            continue
        prev = load(prev_dir, ver) if prev_dir else None
        if prev is None:
            changed = True
        else:
            prev_code = fuzzy_code(prev)
            changed |= any(size != prev_code.get(part, size) for part, size in fuzzy_code(cur).items())
            for key, u in cur.items():
                change = unit_change(prev.get(key), u)
                if change:  # by game too, as a library's file has the same path in every game
                    changes.setdefault((GAME_OF[ver], key), []).append((ver, change))
        rows.append((ver, cur, prev))
    if not changed and not changes:
        return

    cur_lines, cur_vers = summed(cur_dir)
    prev_lines, prev_vers = summed(prev_dir) if prev_dir else ({}, set())

    def compare(name, vers):
        """A line now and in PREV_DIR, the latter None unless each of vers, the builds it sums, has a report there."""
        return cur_lines[name], (prev_lines.get(name) if vers <= prev_vers else None)

    games = list(reversed(GAMES))
    game_vers = {game: cur_vers & set(GAMES[game]) for game in games}
    cur, prev = compare(TOTAL, cur_vers)
    cur_pct, moved, gained, party = pct_change(cur, prev)
    n_games = len({GAME_OF[ver] for ver in cur_vers})
    head = f"{TOTAL} has {n_games} game{'s' if n_games != 1 else ''} **{cur_pct:.2f}%** merged"
    head += (f" ({moved:+.2f}%)" if moved is not None else "") + party
    stats = f"{cur['fuzzy_code']:,} / {cur['total_code']:,} bytes" + (f" ({gained:+,})" if moved is not None else "")
    files = cur["matched_files"] - prev["matched_files"] if prev else 0
    stats += f" · {cur['matched_files']:,} / {cur['files']:,} files" + (f" ({files:+})" if files else "")
    stats += f" across {len(cur_vers)} build{'s' if len(cur_vers) != 1 else ''}"
    lines = [f"{head} `{stats}`"]

    def shares(names, vers_of):
        """Each name's percentage, with its change and 🎉, vers_of giving the builds that a name sums."""
        shown = []
        for name in names:
            if cur_lines[name]["total_code"]:
                cur_pct, moved, _, party = pct_change(*compare(name, vers_of(name)))
                shown.append(f"**{name}** {cur_pct:.2f}%" + (f" ({moved:+.2f}%)" if moved is not None else "") + party)
        return " · ".join(shown)

    lines.append(shares(games, game_vers.get))
    libraries = shares(LIBRARIES.values(), lambda _: cur_vers)
    if libraries:
        lines.append(f"SDK: {libraries}")
    if any(prev for _, _, prev in rows):  # a build new since PREV_DIR (not every build: a first run)
        for ver, _, prev in rows:
            if prev is None:
                units = [u for u in load(cur_dir, ver).values() if u["size"] and not u["library"]]
                matched = sum(u["complete"] for u in units)
                lines.append(f"Added **{GAME_OF[ver]} {ABBREVS.get(ver, ver)}** ({DISCS[ver]}) · {matched:,} / "
                             f"{len(units):,} files matched")

    vers = [ver for ver, _, prev in rows if prev]
    items = []
    for (game, _), per_ver in changes.items():
        rank, gained, line, funcs = per_ver[-1][1]  # the latest build with the change
        builds = [ver for ver, _ in per_ver]
        if builds == [ver for ver in vers if GAME_OF[ver] == game]:
            line += f" ({game})"
        else:
            line += f" ({game} {', '.join(ABBREVS.get(b, b) for b in builds)})"
        items.append((rank, -abs(gained), line.lower(), [line] + funcs))
    groups = [group for *_, group in sorted(items)]
    if not groups:
        print(json.dumps({"username": USERNAME, "content": "\n".join(lines)}))
        return
    lines += ["", contributor()]

    def message(shown, more):
        return "\n".join(lines + shown + ([f"... and {more} more file{'s' if more != 1 else ''}"] if more else []))

    shown = []
    for i, group in enumerate(groups):
        more = len(groups) - i - 1
        if len(message(shown + group, more)) <= MAX_CONTENT:
            shown += group
            continue
        if not shown:  # the first file alone is too long: as many of its lines as fit
            for k in range(len(group) - 1, 0, -1):
                part = group[:k] + [f"- and {len(group) - k} more line{'s' if len(group) - k != 1 else ''}"]
                if len(message(part, more)) <= MAX_CONTENT:
                    shown = part
                    break
            if shown:
                break
        more += 1
        break
    else:
        more = 0
    print(json.dumps({"username": USERNAME, "content": message(shown, more)}))


if __name__ == "__main__":
    main()

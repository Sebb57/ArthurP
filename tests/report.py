#!/usr/bin/env python3
"""
Transforme un ou plusieurs rapports JUnit (ctest --output-junit, ou --gtest_output=xml)
en une page HTML autonome : totaux, répartition par catégorie et par suite, tests les
plus lents, détail des échecs avec leur sortie.

    tests/report.py tests/results/all-latest/junit.xml -o report.html
    tests/report.py a.xml b.xml --title "ArthurP - valgrind"

Affiche aussi un résumé dans le terminal.
"""

from __future__ import annotations

import argparse
import datetime as dt
import html
import sys
import xml.etree.ElementTree as ET
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path

CATEGORY_TEXT = {
    "unit": "Tests unitaires : chaque module isolé (types, attaques, plateau, génération, éval, recherche...)",
    "perft": "Perft : nombre de positions à profondeur N comparé aux valeurs de référence (Stockfish / CPW)",
    "uci": "Protocole UCI en mémoire : commandes, réponses, threads de recherche",
    "integration": "Intégration : le vrai binaire piloté par un pipe, comme une interface graphique",
}


@dataclass
class Case:
    category: str
    suite: str
    name: str
    seconds: float
    status: str  # passed | failed | skipped
    output: str


def split_name(full: str, classname: str) -> tuple[str, str, str]:
    parts = full.split(".")
    if len(parts) >= 3 and parts[0] in CATEGORY_TEXT:
        return parts[0], parts[1], ".".join(parts[2:])
    if len(parts) == 2 and parts[0] in CATEGORY_TEXT:  # integration.<scénario>
        return parts[0], "scénarios", parts[1]
    if classname and classname != full:  # XML GoogleTest : classname = suite
        return "gtest", classname, full
    return "autre", parts[0], ".".join(parts[1:]) or full


def load(paths: list[Path]) -> list[Case]:
    cases = []
    for path in paths:
        root = ET.parse(path).getroot()
        for tc in root.iter("testcase"):
            category, suite, name = split_name(tc.get("name", "?"), tc.get("classname", ""))
            failure = tc.find("failure")
            if failure is None:
                failure = tc.find("error")
            skipped = tc.find("skipped") is not None or tc.get("status") in ("notrun", "disabled")
            output = ""
            if failure is not None:
                output = (failure.get("message", "") + "\n" + (failure.text or "")).strip()
            out = tc.find("system-out")
            if failure is not None and out is not None and out.text:
                output = (output + "\n\n" + out.text).strip()
            status = "failed" if failure is not None else "skipped" if skipped else "passed"
            cases.append(Case(category, suite, name, float(tc.get("time", "0") or 0), status, output))
    return cases


def badge(passed: int, total: int) -> str:
    cls = "ok" if passed == total else "ko"
    return f'<span class="badge {cls}">{passed}/{total}</span>'


def render(cases: list[Case], title: str, log: str) -> str:
    total = len(cases)
    failed = [c for c in cases if c.status == "failed"]
    skipped = sum(c.status == "skipped" for c in cases)
    passed = total - len(failed) - skipped
    seconds = sum(c.seconds for c in cases)

    by_category: dict[str, list[Case]] = defaultdict(list)
    for c in cases:
        by_category[c.category].append(c)

    parts = [f"""<!DOCTYPE html><html lang="fr"><head><meta charset="utf-8"><title>{html.escape(title)}</title>
<style>
body {{ font: 14px/1.45 system-ui, sans-serif; margin: 2rem auto; max-width: 1100px; color: #1d1d1f; padding: 0 1rem; }}
h1 {{ margin-bottom: .2rem; }} .muted {{ color: #6e6e73; }}
.cards {{ display: flex; gap: 1rem; margin: 1.2rem 0; flex-wrap: wrap; }}
.card {{ border: 1px solid #ddd; border-radius: 10px; padding: .8rem 1.2rem; min-width: 140px; }}
.card b {{ display: block; font-size: 1.8rem; }}
.ok {{ color: #1a7f37; }} .ko {{ color: #cf222e; }}
.badge {{ font-weight: 600; padding: 0 .45rem; border-radius: 6px; background: #f0f0f0; }}
.badge.ok {{ background: #dafbe1; }} .badge.ko {{ background: #ffebe9; }}
table {{ border-collapse: collapse; width: 100%; margin: .4rem 0 1rem; }}
td, th {{ border-bottom: 1px solid #eee; padding: .25rem .5rem; text-align: left; }}
td.n {{ text-align: right; font-variant-numeric: tabular-nums; }}
details {{ margin: .3rem 0; }} summary {{ cursor: pointer; }}
pre {{ background: #f6f8fa; padding: .8rem; overflow-x: auto; border-radius: 6px; font-size: 12px; }}
.bar {{ display: inline-block; height: 8px; background: #8ab4f8; border-radius: 4px; vertical-align: middle; }}
</style></head><body>
<h1>{html.escape(title)}</h1>
<div class="muted">{dt.datetime.now():%d/%m/%Y %H:%M}</div>
<div class="cards">
  <div class="card"><b class="{'ok' if not failed else 'ko'}">{passed}/{total - skipped}</b>tests réussis</div>
  <div class="card"><b class="{'ko' if failed else 'ok'}">{len(failed)}</b>échecs</div>
  <div class="card"><b>{skipped}</b>ignorés</div>
  <div class="card"><b>{seconds:.1f} s</b>temps cumulé</div>
</div>"""]

    if failed:
        parts.append("<h2 class='ko'>Échecs</h2>")
        for c in failed:
            parts.append(f"<details open><summary><b>{html.escape(c.category)}.{html.escape(c.suite)}.{html.escape(c.name)}</b></summary>"
                         f"<pre>{html.escape(c.output[-20000:] or '(pas de sortie)')}</pre></details>")

    parts.append("<h2>Par catégorie</h2><table><tr><th>Catégorie</th><th>Résultat</th><th>Temps</th><th>Ce qui est vérifié</th></tr>")
    for category, items in sorted(by_category.items()):
        ok = sum(c.status == "passed" for c in items)
        run = sum(c.status != "skipped" for c in items)
        parts.append(f"<tr><td><b>{category}</b></td><td>{badge(ok, run)}</td><td class='n'>{sum(c.seconds for c in items):.2f} s</td>"
                     f"<td>{html.escape(CATEGORY_TEXT.get(category, ''))}</td></tr>")
    parts.append("</table>")

    parts.append("<h2>Par suite</h2>")
    for category, items in sorted(by_category.items()):
        suites: dict[str, list[Case]] = defaultdict(list)
        for c in items:
            suites[c.suite].append(c)
        parts.append(f"<details><summary><b>{category}</b> ({len(suites)} suites)</summary><table>"
                     "<tr><th>Suite</th><th>Résultat</th><th>Temps</th><th>Tests</th></tr>")
        for suite, tests in sorted(suites.items()):
            ok = sum(c.status == "passed" for c in tests)
            run = sum(c.status != "skipped" for c in tests)
            names = ", ".join(html.escape(c.name) for c in tests[:12]) + (" ..." if len(tests) > 12 else "")
            parts.append(f"<tr><td>{html.escape(suite)}</td><td>{badge(ok, run)}</td>"
                         f"<td class='n'>{sum(c.seconds for c in tests):.2f} s</td><td class='muted'>{names}</td></tr>")
        parts.append("</table></details>")

    slowest = sorted(cases, key=lambda c: -c.seconds)[:15]
    top = max((c.seconds for c in slowest), default=1) or 1
    parts.append("<h2>Tests les plus lents</h2><table>")
    for c in slowest:
        parts.append(f"<tr><td>{html.escape(c.category)}.{html.escape(c.suite)}.{html.escape(c.name)}</td>"
                     f"<td class='n'>{c.seconds:.2f} s</td><td><span class='bar' style='width:{200 * c.seconds / top:.0f}px'></span></td></tr>")
    parts.append("</table>")

    if log:
        parts.append(f"<details><summary>Sortie ctest</summary><pre>{html.escape(log[-60000:])}</pre></details>")
    parts.append("</body></html>")
    return "\n".join(parts)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("junit", nargs="+", type=Path)
    parser.add_argument("-o", "--output", type=Path, default=Path("report.html"))
    parser.add_argument("--title", default="ArthurP - tests")
    parser.add_argument("--log", type=Path, help="sortie ctest à joindre")
    parser.add_argument("--markdown", type=Path, help="ajoute un résumé Markdown à ce fichier (ex. $GITHUB_STEP_SUMMARY)")
    args = parser.parse_args()

    cases = load([p for p in args.junit if p.exists()])
    if not cases:
        print("report: aucun test trouvé", file=sys.stderr)
        return 1
    log = args.log.read_text(errors="replace") if args.log and args.log.exists() else ""
    args.output.write_text(render(cases, args.title, log))

    failed = [c for c in cases if c.status == "failed"]
    by_category: dict[str, list[Case]] = defaultdict(list)
    for c in cases:
        by_category[c.category].append(c)
    for category, items in sorted(by_category.items()):
        ok = sum(c.status == "passed" for c in items)
        print(f"  {category:<12} {ok:>4}/{len(items):<4} {sum(c.seconds for c in items):7.2f} s")
    for c in failed:
        print(f"  ÉCHEC {c.category}.{c.suite}.{c.name}")
    print(f"rapport : {args.output}")
    if args.markdown:
        md = [f"### {args.title} : {'✅' if not failed else '❌'} {len(cases) - len(failed)}/{len(cases)}", "",
              "| Catégorie | Réussis | Temps | Ce qui est vérifié |", "| --- | ---: | ---: | --- |"]
        for category, items in sorted(by_category.items()):
            ok = sum(c.status == "passed" for c in items)
            md.append(f"| {category} | {ok}/{len(items)} | {sum(c.seconds for c in items):.1f} s | {CATEGORY_TEXT.get(category, '')} |")
        for c in failed[:30]:
            md.append(f"\n<details><summary>❌ {c.category}.{c.suite}.{c.name}</summary>\n\n```\n{c.output[-3000:]}\n```\n</details>")
        with open(args.markdown, "a") as f:
            f.write("\n".join(md) + "\n\n")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

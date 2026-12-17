#!/usr/bin/env python3
"""
Mutation testing : « est-ce que les tests attrapent vraiment les bugs ? »

Chaque mutant est un bug réaliste injecté dans une copie du code (en passant oublié, roque à
travers une case attaquée, score de mat faux, marge de temps supprimée...). Pour chacun :
compilation, puis lancement des tests. Un mutant « tué » est détecté par au moins un test ;
un mutant « survivant » montre un trou dans la suite (ou un mutant équivalent, sans effet
observable). Le score de mutation = tués / (tués + survivants).

    tests/mutation.py                 # tous les mutants (quelques minutes)
    tests/mutation.py --list
    tests/mutation.py --only ep-capture,castle-through-check

Le dépôt n'est jamais modifié : tout se passe dans build-mutation/.
"""

from __future__ import annotations

import argparse
import datetime as dt
import shutil
import subprocess
import sys
import time
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WORK = ROOT / "build-mutation"
TREE = WORK / "tree"
BUILD = WORK / "build"

MOVEGEN = "src/engine/moveGeneration/MoveGenerator.cpp"
ATTACKS = "src/engine/moveGeneration/Attacks.hpp"
BITBOARD = "src/engine/Bitboard.cpp"
SEARCH = "src/engine/search/Search.cpp"
TIME = "src/engine/search/TimeManager.cpp"
EVAL = "src/eval/Eval.hpp"
PERFT = "src/engine/Perft.cpp"
UCI = "src/protocol/UCI.cpp"
HELPERS = "src/utils/helpers.cpp"


@dataclass(frozen=True)
class Mutant:
    id: str
    file: str
    original: str
    mutated: str
    description: str


MUTANTS = [
    # --- génération de coups -------------------------------------------------------------
    Mutant("promo-white-only", MOVEGEN, "rankBB(0) | rankBB(7);", "rankBB(7);",
           "les pions noirs ne sont jamais promus"),
    Mutant("no-knight-underpromotion", MOVEGEN, "{QUEEN, ROOK, BISHOP, KNIGHT}", "{QUEEN, ROOK, BISHOP}",
           "sous-promotion en cavalier oubliée"),
    Mutant("black-double-push-rank", MOVEGEN, "rankBB(Us == WHITE ? 2 : 5)", "rankBB(Us == WHITE ? 2 : 4)",
           "double poussée noire calculée depuis la mauvaise rangée"),
    Mutant("double-push-through-piece", MOVEGEN, "shift<up>(singlePushes & thirdRank) & empty;", "shift<up>(singlePushes & thirdRank);",
           "double poussée vers une case occupée"),
    Mutant("ep-wrong-side", MOVEGEN, "PAWN_ATTACKS[~Us][enPassant] & pawns", "PAWN_ATTACKS[Us][enPassant] & pawns",
           "prise en passant cherchée du mauvais côté"),
    Mutant("pieces-never-capture", MOVEGEN, "const bitboardType notOwn = ~board.getColorPieces(Us);", "const bitboardType notOwn = ~board.getOccupied();",
           "les pièces (hors pions) ne capturent plus"),
    Mutant("castle-through-pieces", MOVEGEN, "const bool isPathEmpty = (board.getOccupied() & castling.mustBeEmpty()) == 0;", "const bool isPathEmpty = true;",
           "roque alors que des pièces sont entre le roi et la tour"),
    Mutant("castle-through-check", MOVEGEN, "squaresOf(squareRange(move.from, move.to))", "squaresOf(squareRange(move.to, move.to))",
           "roque en échec ou à travers une case attaquée"),
    Mutant("legality-wrong-king", MOVEGEN, "return !isInCheck(next, us);", "return !isInCheck(next, ~us);",
           "légalité testée sur le roi adverse"),
    Mutant("pawn-attacks-inverted", MOVEGEN, "(PAWN_ATTACKS[~by][sq] & board.getPieceBitboard(by, PAWN))", "(PAWN_ATTACKS[by][sq] & board.getPieceBitboard(by, PAWN))",
           "attaques de pion dans le mauvais sens"),
    Mutant("kings-may-touch", MOVEGEN, "|| (attacks<KING>(sq, occupied) & board.getPieceBitboard(by, KING)) != 0", "",
           "le roi adverse n'attaque plus : rois adjacents autorisés"),
    Mutant("queen-no-diagonal-check", MOVEGEN, "(board.getPieceBitboard(by, BISHOP) | queens)", "board.getPieceBitboard(by, BISHOP)",
           "échec de la dame en diagonale ignoré"),
    # --- attaques glissantes ---------------------------------------------------------------
    Mutant("ray-wrong-blocker", ATTACKS, "D.offset() > 0 ? std::countr_zero(blockers)", "D.offset() < 0 ? std::countr_zero(blockers)",
           "rayon arrêté au bloqueur le plus éloigné"),
    Mutant("ray-cannot-capture", ATTACKS, "return RAY<D>[sq] ^ RAY<D>[nearest];", "return RAY<D>[sq] ^ RAY<D>[nearest] ^ squareBB(nearest);",
           "une pièce glissante ne peut plus prendre le bloqueur"),
    # --- makeMove ----------------------------------------------------------------------------
    Mutant("ep-captured-pawn-stays", BITBOARD, "removePiece(makeSquare(fileOf(move.to), rankOf(move.from)));", "removePiece(makeSquare(fileOf(move.from), rankOf(move.to)));",
           "le pion pris en passant reste sur l'échiquier"),
    Mutant("rook-capture-keeps-right", BITBOARD, "castlingRights &= ~(castlingRightsLost(move.from) | castlingRightsLost(move.to));", "castlingRights &= ~castlingRightsLost(move.from);",
           "prendre une tour ne retire pas le droit de roque adverse"),
    Mutant("ep-square-on-single-push", BITBOARD, "std::abs(move.to - move.from) == 16", "std::abs(move.to - move.from) == 8",
           "case en passant posée après une simple poussée"),
    Mutant("ep-square-wrong", BITBOARD, "enPassantSquare = (move.from + move.to) / 2;", "enPassantSquare = move.to;",
           "case en passant = case d'arrivée du pion"),
    Mutant("promotion-always-queen", BITBOARD, "putPiece(makePiece(sideToMove, move.promotionPiece), move.to);", "putPiece(makePiece(sideToMove, QUEEN), move.to);",
           "toute promotion donne une dame"),
    Mutant("castle-moves-both-rooks", BITBOARD, "if (castling.kingTo == move.to)", "if (castling.kingFrom == move.from)",
           "le roque déplace les deux tours"),
    Mutant("fen-keeps-impossible-right", BITBOARD,
           "if (board[right.kingFrom] != makePiece(color, KING) || board[right.rookFrom] != makePiece(color, ROOK))",
           "if (board[right.kingFrom] != makePiece(color, KING))",
           "FEN : droit de roque conservé alors que la tour n'est plus là"),
    # --- perft ------------------------------------------------------------------------------
    Mutant("perft-bulk-off-by-one", PERFT, "if (depth == 1)\n        return moves.size();", "if (depth == 1)\n        return moves.size() + 1;",
           "comptage en bloc faux d'une unité"),
    # --- recherche ----------------------------------------------------------------------------
    Mutant("mate-without-distance", SEARCH, "? -MATE + ply : 0;", "? -MATE : 0;",
           "mat sans distance : le moteur ne choisit plus le mat le plus court"),
    Mutant("stalemate-is-mate", SEARCH, "? -MATE + ply : 0;", "? -MATE + ply : -MATE + ply;",
           "le pat est évalué comme un mat"),
    Mutant("alpha-never-raised", SEARCH, "        alpha = std::max(alpha, score);\n", "",
           "alpha jamais relevé : la valeur de la recherche est fausse"),
    Mutant("beta-cutoff-off", SEARCH, "if (score >= beta)\n            return score;", "if (score >= beta + 1000000000)\n            return score;",
           "plus de coupure bêta (résultat juste, recherche beaucoup plus lente)"),
    Mutant("root-ply-off-by-one", SEARCH, "-negamax(next, depth - 1, -INF, -alpha, 1, ctx);", "-negamax(next, depth - 1, -INF, -alpha, 0, ctx);",
           "ply de départ faux : distance au mat décalée"),
    Mutant("mate-in-rounding", SEARCH, "(MATE - score + 1) / 2", "(MATE - score) / 2",
           "« mate N » mal arrondi dans la sortie UCI"),
    # --- gestion du temps ---------------------------------------------------------------------
    Mutant("movetime-hard-doubled", TIME, ".hardMs = budget}", ".hardMs = budget * 2}",
           "go movetime dépasse le temps demandé"),
    Mutant("no-move-overhead", TIME, "std::max<std::int64_t>(timeLeft - MOVE_OVERHEAD_MS, 1);", "std::max<std::int64_t>(timeLeft, 1);",
           "plus de marge de sécurité : perte au temps possible"),
    Mutant("increment-ignored", TIME, "+ increment * 3 / 4", "+ increment * 0",
           "l'incrément n'est pas utilisé"),
    # --- évaluation -----------------------------------------------------------------------------
    Mutant("eval-tables-not-flipped", EVAL, ": sq;\n}", ": engine::makeSquare(engine::fileOf(sq), 7 - engine::rankOf(sq));\n}",
           "tables PSQT non retournées pour les noirs"),
    Mutant("bishop-pair-single", EVAL, "std::popcount(pieces) >= 2", "std::popcount(pieces) >= 1",
           "bonus de paire de fous avec un seul fou"),
    Mutant("eval-not-side-relative", EVAL, "return board.getSideToMove() == engine::WHITE ? whiteScore : -whiteScore;", "return whiteScore;",
           "score toujours du point de vue des blancs (negamax cassé)"),
    Mutant("phase-not-clamped", EVAL, "phase = std::min(phase, detail::MAX_PHASE);", "",
           "phase non bornée (seulement visible après promotions)"),
    # --- protocole ----------------------------------------------------------------------------------
    Mutant("uci-movestogo-ignored", UCI, "limits.movesToGo = readNumber<int>(iss);", "(void)readNumber<int>(iss);",
           "movestogo ignoré"),
    Mutant("split-drops-last-token", HELPERS, "if (!input.empty())\n        result.push_back(token);", "",
           "régression du bug corrigé : splitString perd le dernier mot"),
]


def run(cmd: list[str], timeout: float, cwd: Path | None = None) -> tuple[int, str]:
    try:
        proc = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, timeout=timeout)
        return proc.returncode, proc.stdout + proc.stderr
    except subprocess.TimeoutExpired as error:
        out = (error.stdout or b"").decode(errors="replace") if isinstance(error.stdout, bytes) else (error.stdout or "")
        return -999, out + "\n[timeout]"


def sync_tree() -> None:
    TREE.mkdir(parents=True, exist_ok=True)
    for name in ("src", "tests"):
        if (TREE / name).exists():
            shutil.rmtree(TREE / name)
        shutil.copytree(ROOT / name, TREE / name, ignore=shutil.ignore_patterns("results", "__pycache__"))
    for name in ("CMakeLists.txt",):
        shutil.copy2(ROOT / name, TREE / name)


def configure() -> None:
    code, out = run(["cmake", "-S", str(TREE), "-B", str(BUILD), "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
                     "-DARTHURP_BUILD_TESTS=ON", "-DARTHURP_ENABLE_LTO=OFF", f"-DARTHURP_OUTPUT_DIR={BUILD}"], 600)
    if code != 0:
        sys.exit(f"configuration impossible :\n{out}")


def build() -> tuple[bool, str]:
    code, out = run(["cmake", "--build", str(BUILD)], 900)
    return code == 0, out


def first_failure(output: str) -> str:
    for line in output.splitlines():
        if line.startswith("[  FAILED  ]") and "listed below" not in line and " tests, " not in line:
            return line.removeprefix("[  FAILED  ]").strip().split(" (")[0]
        if line.startswith("FAIL ") or line.startswith("ÉCHEC"):
            return line.strip()
    return ""


def run_tests(timeout: float) -> tuple[str, str]:
    """Renvoie (détecté_par, détail) ; détecté_par vide si aucun test n'échoue."""
    stages = [
        ("unit", [str(BUILD / "tests" / "ArthurP_tests"), "--gtest_fail_fast", "--gtest_brief=1"]),
        ("perft", [str(BUILD / "tests" / "ArthurP_perft_tests"), "--gtest_fail_fast", "--gtest_brief=1"]),
        ("uci", [str(BUILD / "tests" / "ArthurP_uci_tests"), "--gtest_fail_fast", "--gtest_brief=1"]),
        ("integration", [sys.executable, str(TREE / "tests" / "integration" / "uci_integration.py"), "--engine", str(BUILD / "ArthurP")]),
    ]
    for stage, cmd in stages:
        code, out = run(cmd, timeout, cwd=BUILD)
        if code == -999:
            return f"{stage} (timeout)", "boucle infinie ou recherche qui ne s'arrête plus"
        if code != 0:
            return stage, first_failure(out) or out.strip().splitlines()[-1] if out.strip() else "code de sortie non nul"
    return "", ""


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--list", action="store_true")
    parser.add_argument("--only", help="ids séparés par des virgules")
    parser.add_argument("--timeout", type=float, default=180, help="secondes par étape de test")
    parser.add_argument("--out", type=Path, help="dossier du rapport (défaut tests/results/mutation-<date>)")
    args = parser.parse_args()

    if args.list:
        for m in MUTANTS:
            print(f"{m.id:<28} {m.file:<44} {m.description}")
        return 0
    mutants = MUTANTS
    if args.only:
        wanted = set(args.only.split(","))
        mutants = [m for m in MUTANTS if m.id in wanted]

    out_dir = args.out or ROOT / "tests" / "results" / f"mutation-{dt.datetime.now():%Y-%m-%d_%H-%M-%S}"
    out_dir.mkdir(parents=True, exist_ok=True)

    print(f"[mutation] copie du code dans {TREE} et compilation de référence (sans LTO)...", file=sys.stderr)
    sync_tree()
    configure()
    ok, log = build()
    if not ok:
        sys.exit(f"le code non muté ne compile pas :\n{log[-3000:]}")
    caught, _ = run_tests(args.timeout)
    if caught:
        sys.exit(f"les tests échouent déjà sans mutation ({caught}) : corriger d'abord")

    results = []
    start_all = time.monotonic()
    for i, m in enumerate(mutants, 1):
        path = TREE / m.file
        source = path.read_text()
        count = source.count(m.original)
        if count != 1:
            results.append((m, "invalide", f"motif trouvé {count} fois", 0.0))
            print(f"[mutation] {i:>2}/{len(mutants)} {m.id:<28} INVALIDE (motif trouvé {count} fois)", file=sys.stderr)
            continue
        start = time.monotonic()
        path.write_text(source.replace(m.original, m.mutated))
        try:
            built, build_log = build()
            if not built:
                status, detail = "non compilable", build_log.strip().splitlines()[-1] if build_log.strip() else ""
            else:
                by, detail = run_tests(args.timeout)
                status = f"tué ({by})" if by else "SURVIVANT"
        finally:
            path.write_text(source)
        elapsed = time.monotonic() - start
        results.append((m, status, detail, elapsed))
        print(f"[mutation] {i:>2}/{len(mutants)} {m.id:<28} {status:<22} {elapsed:5.1f}s  {detail[:70]}", file=sys.stderr)
    build()  # remet le build dans l'état non muté

    killed = sum(r[1].startswith("tué") for r in results)
    survived = [r for r in results if r[1] == "SURVIVANT"]
    scored = killed + len(survived)
    score = 100 * killed / scored if scored else 0.0

    lines = [
        "# Mutation testing ArthurP\n",
        f"{dt.datetime.now():%d/%m/%Y %H:%M}, {len(results)} mutants, {time.monotonic() - start_all:.0f} s.\n",
        f"**Score de mutation : {killed}/{scored} = {score:.0f} %** (mutants tués / mutants compilables).\n",
        "| Mutant | Bug injecté | Fichier | Résultat | Premier test en échec |",
        "| --- | --- | --- | --- | --- |",
    ]
    for m, status, detail, _ in results:
        lines.append(f"| `{m.id}` | {m.description} | `{m.file.removeprefix('src/')}` | {status} | {detail.replace('|', '/')[:90]} |")
    if survived:
        lines.append("\n## Survivants\n")
        lines.append("Un survivant est soit un trou dans les tests (ajouter un test qui le tue), soit un mutant")
        lines.append("équivalent qui ne change aucun résultat observable (à justifier).\n")
        for m, *_ in survived:
            lines.append(f"- `{m.id}` : {m.description}")
    report = "\n".join(lines) + "\n"
    (out_dir / "mutation.md").write_text(report)
    print(report)
    print(f"[mutation] rapport : {out_dir / 'mutation.md'}", file=sys.stderr)
    return 0 if not survived else 1


if __name__ == "__main__":
    sys.exit(main())

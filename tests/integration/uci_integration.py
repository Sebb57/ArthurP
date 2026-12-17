#!/usr/bin/env python3
"""
Tests d'intégration du binaire ArthurP : on le lance comme le fait une GUI (cutechess,
Arena, lichess-bot) et on le pilote par stdin/stdout. Chaque scénario a un timeout :
un deadlock fait échouer le test au lieu de bloquer la CI.

Usage :
    uci_integration.py --engine build-test/ArthurP               # tous les scénarios
    uci_integration.py --engine build-test/ArthurP --scenario stop_during_infinite
    uci_integration.py --list                                    # noms (utilisé par CTest)
"""

from __future__ import annotations

import argparse
import queue
import re
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path
from typing import Callable

SCENARIOS: dict[str, Callable[["Engine"], None]] = {}
BESTMOVE = re.compile(r"^bestmove [a-h][1-8][a-h][1-8][qrbn]?$")
INFO = re.compile(r"^info depth \d+ score (cp|mate) -?\d+ nodes \d+ nps \d+ time \d+ pv [a-h][1-8][a-h][1-8][qrbn]?$")
KIWIPETE = "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1"
# l'Immortelle (Anderssen-Kieseritzky, 1851), qui finit sur 23.Fe7#
IMMORTAL = ("e2e4 e7e5 f2f4 e5f4 f1c4 d8h4 e1f1 b7b5 c4b5 g8f6 g1f3 h4h6 d2d3 f6h5 f3h4 h6g5 h4f5 c7c6 "
            "g2g4 h5f6 h1g1 c6b5 h2h4 g5g6 h4h5 g6g5 d1f3 f6g8 c1f4 g5f6 b1c3 f8c5 c3d5 f6b2 f4d6 c5g1 "
            "e4e5 b2a1 f1e2 b8a6 f5g7 e8d8 f3f6 g8f6 d6e7").split()


class Failure(Exception):
    pass


def scenario(fn: Callable[["Engine"], None]) -> Callable[["Engine"], None]:
    SCENARIOS[fn.__name__] = fn
    return fn


def check(condition: bool, message: str) -> None:
    if not condition:
        raise Failure(message)


class Engine:
    def __init__(self, binary: Path, args: list[str] | None = None):
        self.cwd = tempfile.TemporaryDirectory(prefix="arthurp-it-")  # arthurp.log atterrit ici
        self.proc = subprocess.Popen([str(binary), *(args or [])], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                     stderr=subprocess.STDOUT, text=True, bufsize=1, cwd=self.cwd.name)
        self.lines: queue.Queue[str | None] = queue.Queue()
        self.history: list[str] = []
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self) -> None:
        assert self.proc.stdout
        for line in self.proc.stdout:
            self.lines.put(line.rstrip("\r\n"))
        self.lines.put(None)

    def send(self, line: str) -> None:
        assert self.proc.stdin
        self.proc.stdin.write(line + "\n")
        self.proc.stdin.flush()

    def expect(self, pattern: str, timeout: float = 10.0) -> list[str]:
        """Lignes reçues jusqu'à celle qui matche `pattern` (incluse)."""
        regex = re.compile(pattern)
        deadline = time.monotonic() + timeout
        received: list[str] = []
        while time.monotonic() < deadline:
            try:
                line = self.lines.get(timeout=max(deadline - time.monotonic(), 0.01))
            except queue.Empty:
                break
            if line is None:
                raise Failure(f"le moteur s'est arrêté en attendant '{pattern}' (reçu : {received[-5:]})")
            received.append(line)
            self.history.append(line)
            if regex.search(line):
                return received
        raise Failure(f"pas de '{pattern}' en {timeout}s (reçu : {received[-5:]})")

    def silent_for(self, pattern: str, seconds: float) -> bool:
        """True si aucune ligne ne matche `pattern` pendant `seconds`."""
        regex = re.compile(pattern)
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            try:
                line = self.lines.get(timeout=max(deadline - time.monotonic(), 0.01))
            except queue.Empty:
                return True
            if line is None:
                return False
            self.history.append(line)
            if regex.search(line):
                return False
        return True

    def uci(self) -> None:
        self.send("uci")
        self.expect("^uciok$")

    def perft(self, depth: int) -> int:
        self.send(f"go perft {depth}")
        return int(self.expect("^Nodes searched: ")[-1].split(":")[1])

    def legal_moves(self) -> set[str]:
        self.send("go perft 1")
        return {l.split(":")[0] for l in self.expect("^Nodes searched: ") if re.match(r"^[a-h][1-8][a-h][1-8][qrbn]?: 1$", l)}

    def wait_exit(self, timeout: float) -> int:
        try:
            return self.proc.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            raise Failure(f"le processus ne s'est pas arrêté en {timeout}s") from None

    def close(self) -> None:
        if self.proc.poll() is None:
            self.proc.kill()
            self.proc.wait()
        self.cwd.cleanup()


# --- Démarrage ------------------------------------------------------------------

@scenario
def handshake(e: Engine) -> None:
    e.send("uci")
    lines = e.expect("^uciok$")
    check(lines[0] == "id name ArthurP", f"première ligne : {lines[0]!r}")
    check(any(l.startswith("id author ") for l in lines), "pas de 'id author'")
    e.send("isready")
    e.expect("^readyok$")


@scenario
def unknown_protocol_exits_with_error(e: Engine) -> None:
    e.send("xboard")
    e.expect("Unknown protocol")
    check(e.wait_exit(5) != 0, "code de retour 0 pour un protocole inconnu")


@scenario
def eof_on_stdin_exits_cleanly(e: Engine) -> None:
    e.uci()
    assert e.proc.stdin
    e.proc.stdin.close()
    check(e.wait_exit(5) == 0, "code de retour non nul à la fin de stdin")


@scenario
def quit_exits_cleanly(e: Engine) -> None:
    e.uci()
    e.send("quit")
    check(e.wait_exit(5) == 0, "code de retour non nul après quit")


# --- Positions --------------------------------------------------------------------

@scenario
def perft_matches_reference(e: Engine) -> None:
    e.uci()
    e.send("position startpos")
    check(e.perft(4) == 197281, "perft(4) startpos")
    e.send(f"position fen {KIWIPETE}")
    check(e.perft(3) == 97862, "perft(3) kiwipete")


@scenario
def long_real_game(e: Engine) -> None:
    e.uci()
    e.send("position startpos moves " + " ".join(IMMORTAL))
    # 23.Be7# : les noirs sont mats, aucun coup légal
    check(e.perft(1) == 0, "l'Immortelle doit finir sur un mat")
    e.send("position startpos moves " + " ".join(IMMORTAL[:-1]))
    check("d6e7" in e.legal_moves(), "le coup du mat doit être légal")


@scenario
def illegal_move_is_ignored(e: Engine) -> None:
    e.uci()
    e.send("position startpos moves e2e4 e7e5 e1e3 g1f3")
    check(e.perft(1) == 29, "la position doit être celle après e2e4 e7e5 (29 coups blancs)")
    e.send("isready")
    e.expect("^readyok$")


@scenario
def garbage_input_is_survived(e: Engine) -> None:
    e.uci()
    for line in ["", "   ", "position", "position fen", "position fen not/a/fen", "go perft", "go depth",
                 "go wtime abc", "setoption", "x" * 10000, "position startpos moves z9z9", "\t\t"]:
        e.send(line)
    e.send("isready")
    e.expect("^readyok$", timeout=20)
    e.send("position startpos")
    check(e.perft(2) == 400, "le moteur doit rester utilisable")


# --- Recherche ------------------------------------------------------------------

@scenario
def go_depth_output_format(e: Engine) -> None:
    e.uci()
    e.send("position startpos")
    e.send("go depth 4")
    lines = e.expect("^bestmove", timeout=30)
    infos = [l for l in lines if l.startswith("info")]
    check(len(infos) == 4, f"4 lignes info attendues, {len(infos)} reçues")
    for line in infos:
        check(INFO.match(line) is not None, f"ligne info mal formée : {line}")
    check(BESTMOVE.match(lines[-1]) is not None, f"bestmove mal formé : {lines[-1]}")


@scenario
def bestmove_is_legal(e: Engine) -> None:
    e.uci()
    e.send(f"position fen {KIWIPETE}")
    legal = e.legal_moves()
    e.send("go depth 3")
    move = e.expect("^bestmove", timeout=30)[-1].split()[1]
    check(move in legal, f"{move} n'est pas légal")


@scenario
def go_movetime_is_respected(e: Engine) -> None:
    e.uci()
    e.send("position startpos")
    start = time.monotonic()
    e.send("go movetime 300")
    e.expect("^bestmove", timeout=5)
    elapsed = time.monotonic() - start
    check(elapsed < 1.5, f"movetime 300 ms mais réponse en {elapsed:.2f}s")


@scenario
def go_clock_low_time(e: Engine) -> None:
    e.uci()
    e.send("position startpos moves e2e4")
    start = time.monotonic()
    e.send("go wtime 500 btime 500 winc 0 binc 0")
    e.expect("^bestmove", timeout=5)
    check(time.monotonic() - start < 0.5, "500 ms à la pendule : la réponse doit arriver avant la chute")


@scenario
def stop_during_infinite(e: Engine) -> None:
    e.uci()
    e.send("position startpos")
    e.send("go infinite")
    check(e.silent_for("^bestmove", 0.5), "go infinite s'est arrêté tout seul")
    e.send("stop")
    e.expect("^bestmove", timeout=2)


@scenario
def isready_during_search(e: Engine) -> None:
    e.uci()
    e.send("position startpos")
    e.send("go infinite")
    e.send("isready")
    lines = e.expect("^readyok$", timeout=2)
    check(not any(l.startswith("bestmove") for l in lines), "isready a interrompu la recherche")
    e.send("stop")
    e.expect("^bestmove", timeout=2)


@scenario
def quit_during_search(e: Engine) -> None:
    e.uci()
    e.send("position startpos")
    e.send("go infinite")
    time.sleep(0.2)
    e.send("quit")
    check(e.wait_exit(3) == 0, "quit pendant la recherche")


@scenario
def eof_during_search(e: Engine) -> None:
    e.uci()
    e.send("position startpos")
    e.send("go infinite")
    time.sleep(0.2)
    assert e.proc.stdin
    e.proc.stdin.close()
    e.wait_exit(3)


@scenario
def repeated_new_games(e: Engine) -> None:
    e.uci()
    for _ in range(100):
        e.send("ucinewgame")
        e.send("isready")
        e.expect("^readyok$", timeout=2)


@scenario
def full_game_like_a_gui(e: Engine) -> None:
    """Une partie contre lui-même : position + go à chaque coup, jusqu'au mat ou 80 demi-coups."""
    e.uci()
    e.send("ucinewgame")
    moves: list[str] = []
    for _ in range(80):
        e.send("position startpos moves " + " ".join(moves) if moves else "position startpos")
        e.send("go wtime 1000 btime 1000 winc 50 binc 50")
        best = e.expect("^bestmove", timeout=15)[-1].split()
        if len(best) < 2:
            break
        moves.append(best[1])
    check(len(moves) >= 10, "la partie s'est arrêtée trop tôt")


# --- Ligne de commande ----------------------------------------------------------

def run_cli(binary: Path, *args: str, timeout: float = 120) -> subprocess.CompletedProcess[str]:
    with tempfile.TemporaryDirectory(prefix="arthurp-it-") as cwd:
        return subprocess.run([str(binary), *args], capture_output=True, text=True, timeout=timeout, cwd=cwd)


def bench_is_deterministic(binary: Path) -> None:
    runs = [run_cli(binary, "bench", "3") for _ in range(2)]
    for run in runs:
        check(run.returncode == 0, f"bench a échoué : {run.stderr}")
    nodes = [re.search(r"Nodes searched: (\d+)", r.stdout) for r in runs]
    check(all(nodes), "pas de 'Nodes searched' dans la sortie de bench")
    check(nodes[0].group(1) == nodes[1].group(1), f"bench non déterministe : {nodes[0].group(1)} != {nodes[1].group(1)}")


def bench_rejects_bad_arguments(binary: Path) -> None:
    for args in (["bench", "abc"], ["bench", "0"], ["bench", "-2"], ["frobnicate"]):
        run = run_cli(binary, *args, timeout=10)
        check(run.returncode != 0, f"{' '.join(args)} : code de retour 0")


CLI_SCENARIOS: dict[str, Callable[[Path], None]] = {
    "bench_is_deterministic": bench_is_deterministic,
    "bench_rejects_bad_arguments": bench_rejects_bad_arguments,
}


def run(binary: Path, name: str) -> bool:
    start = time.monotonic()
    engine = None
    try:
        if name in CLI_SCENARIOS:
            CLI_SCENARIOS[name](binary)
        else:
            engine = Engine(binary)
            SCENARIOS[name](engine)
        print(f"[  OK  ] {name} ({time.monotonic() - start:.2f}s)")
        return True
    except (Failure, subprocess.TimeoutExpired) as error:
        print(f"[ FAIL ] {name} : {error}")
        if engine and engine.history:
            print("         dernières lignes du moteur : " + " | ".join(engine.history[-8:]))
        return False
    finally:
        if engine:
            engine.close()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--engine", type=Path, help="binaire ArthurP")
    parser.add_argument("--scenario", action="append", help="scénario à lancer (plusieurs possibles)")
    parser.add_argument("--list", action="store_true", help="affiche les scénarios")
    args = parser.parse_args()

    names = list(SCENARIOS) + list(CLI_SCENARIOS)
    if args.list:
        print("\n".join(names))
        return 0
    if not args.engine or not args.engine.exists():
        parser.error("--engine doit pointer sur le binaire ArthurP")
    selected = args.scenario or names
    unknown = [n for n in selected if n not in names]
    if unknown:
        parser.error(f"scénario inconnu : {', '.join(unknown)}")
    results = [run(args.engine.resolve(), name) for name in selected]
    print(f"{sum(results)}/{len(results)} scénarios OK")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())

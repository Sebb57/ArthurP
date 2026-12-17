#!/usr/bin/env bash
# Lance les tests d'ArthurP et range les résultats dans tests/results/<mode>-<date>/
# (ctest.log, junit.xml, report.html, et pour coverage le rapport gcovr).
#
#   tests/run.sh               # = all : unitaires + perft rapide + UCI + intégration (~10 s)
#   tests/run.sh quick         # unitaires + UCI en mémoire (~3 s), pour itérer
#   tests/run.sh long          # + perft complet (~1,6 milliard de nœuds, quelques minutes)
#   tests/run.sh asan          # Debug + AddressSanitizer + UndefinedBehaviorSanitizer
#   tests/run.sh tsan          # ThreadSanitizer (thread de recherche, stop, quit)
#   tests/run.sh valgrind      # memcheck sur les tests unitaires et UCI
#   tests/run.sh coverage      # couverture ligne/branche (gcovr), rapport HTML
#   tests/run.sh mutation      # mutation testing : les tests détectent-ils des bugs injectés ?
#   tests/run.sh every         # all + asan + tsan + coverage, avec un tableau récapitulatif
#
# Options : -R <regex> (filtre ctest), -j <n>, --open (ouvre le rapport HTML).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
RESULTS="$ROOT/tests/results"
MODE="all"
FILTER=()
JOBS="$(nproc 2>/dev/null || echo 4)"
OPEN=0

info() { printf '\033[1;34m[tests]\033[0m %s\n' "$*" >&2; }
ok() { printf '\033[1;32m[tests] %s\033[0m\n' "$*" >&2; }
fail() { printf '\033[1;31m[tests] %s\033[0m\n' "$*" >&2; }

while [[ $# -gt 0 ]]; do
    case "$1" in
        quick | all | long | asan | tsan | valgrind | coverage | mutation | every) MODE=$1; shift ;;
        -R) FILTER=(-R "$2"); shift 2 ;;
        -j) JOBS=$2; shift 2 ;;
        --open) OPEN=1; shift ;;
        -h | --help) sed -n '2,17p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) fail "argument inconnu : $1"; exit 2 ;;
    esac
done

configure_and_build() { # preset [extra cmake args...]
    local preset=$1
    shift
    info "configuration + compilation (preset $preset)..."
    cmake --preset "$preset" -S "$ROOT" "$@" >"$RUN/configure.log" 2>&1 || {
        cat "$RUN/configure.log" >&2
        return 1
    }
    cmake --build --preset "$preset" -j "$JOBS" >"$RUN/build.log" 2>&1 || {
        tail -n 40 "$RUN/build.log" >&2
        return 1
    }
}

run_ctest() { # test-preset [ctest args...]
    local preset=$1 status=0
    shift
    info "ctest --preset $preset $*"
    (cd "$ROOT" && ctest --preset "$preset" -j "$JOBS" --output-junit "$RUN/junit.xml" "${FILTER[@]}" "$@") \
        2>&1 | tee "$RUN/ctest.log" | grep -E "tests passed|tests failed|\*\*\*Failed|\*\*\*Exception|Timeout|Total Test time" >&2 ||
        true
    status=${PIPESTATUS[0]}
    grep -q "100% tests passed" "$RUN/ctest.log" || status=1
    python3 "$ROOT/tests/report.py" "$RUN/junit.xml" -o "$RUN/report.html" --title "ArthurP - $MODE" \
        --log "$RUN/ctest.log" >/dev/null 2>&1 || true
    return "$status"
}

run_mode() {
    local mode=$1
    RUN="$RESULTS/$mode-$(date +%Y-%m-%d_%H-%M-%S)"
    mkdir -p "$RUN"
    ln -sfn "$RUN" "$RESULTS/$mode-latest"
    case "$mode" in
        quick)
            configure_and_build test && run_ctest test -L "unit|uci" -LE integration
            ;;
        all)
            configure_and_build test && run_ctest test
            ;;
        long)
            configure_and_build test-long && run_ctest test-long
            ;;
        asan)
            configure_and_build debug-sanitize && run_ctest debug-sanitize
            ;;
        tsan)
            # Si les binaires TSan plantent au démarrage ("unexpected memory mapping"), l'ASLR du
            # noyau est trop large : sudo sysctl vm.mmap_rnd_bits=28
            configure_and_build tsan && run_ctest tsan -L "unit|uci|integration" -LE perft
            ;;
        valgrind)
            # -O3 + symboles (10x plus rapide que Debug sous valgrind) ; --fair-sched pour que le
            # thread qui envoie `stop` ne soit pas affamé par le thread de recherche. Les parties
            # aléatoires et les longues recherches sont exclues : ASan couvre déjà toute la suite.
            command -v valgrind >/dev/null || { fail "valgrind introuvable"; return 1; }
            local build="$ROOT/build-valgrind" status=0 bin
            info "configuration + compilation (Release + symboles, build-valgrind)..."
            { cmake --preset test -S "$ROOT" -B "$build" -DARTHURP_PROFILING=ON -DARTHURP_ENABLE_LTO=OFF \
                -DARTHURP_OUTPUT_DIR="$build" && cmake --build "$build" -j "$JOBS"; } >"$RUN/build.log" 2>&1 || {
                tail -n 40 "$RUN/build.log" >&2
                return 1
            }
            # perft limité aux cas < 200 000 nœuds : la mémoire est la même, seule la durée change
            export ARTHURP_PERFT_MAX_NODES=200000
            for bin in ArthurP_tests ArthurP_perft_tests ArthurP_uci_tests; do
                info "valgrind memcheck : $bin"
                valgrind --error-exitcode=99 --leak-check=full --errors-for-leak-kinds=definite --fair-sched=yes \
                    --log-file="$RUN/valgrind-$bin.log" "$build/tests/$bin" \
                    --gtest_filter='-Property.*:*Random*:*MatchesNaive*:AlphaBeta.*:Bench.*:SearchLimits.SameSearch*' \
                    --gtest_output="xml:$RUN/$bin.xml" >"$RUN/$bin.out" 2>&1 || status=1
                grep -E "ERROR SUMMARY|definitely lost" "$RUN/valgrind-$bin.log" >&2 || true
            done
            python3 "$ROOT/tests/report.py" "$RUN"/*.xml -o "$RUN/report.html" --title "ArthurP - valgrind" >&2 || status=1
            return "$status"
            ;;
        coverage)
            command -v gcovr >/dev/null || { fail "gcovr introuvable (pip install gcovr)"; return 1; }
            configure_and_build coverage || return 1
            find "$ROOT/build-coverage" -name '*.gcda' -delete
            local status=0
            run_ctest coverage || status=1
            info "rapport gcovr..."
            mkdir -p "$RUN/coverage"
            (cd "$ROOT" && gcovr --root . --filter 'src/' --object-directory build-coverage \
                --exclude-unreachable-branches --exclude-throw-branches \
                --gcov-ignore-parse-errors=suspicious_hits.warn_once_per_file \
                --html-details "$RUN/coverage/index.html" --cobertura "$RUN/coverage.xml" \
                --json-summary "$RUN/coverage.json" --txt "$RUN/coverage.txt" --print-summary) \
                >"$RUN/coverage-summary.txt" 2>&1 || status=1
            tail -n 3 "$RUN/coverage-summary.txt" >&2
            return "$status"
            ;;
        mutation)
            python3 "$ROOT/tests/mutation.py" --out "$RUN"
            ;;
    esac
}

summary=()
overall=0
if [[ $MODE == every ]]; then
    modes=(all asan tsan coverage)
else
    modes=("$MODE")
fi
for mode in "${modes[@]}"; do
    start=$(date +%s)
    if run_mode "$mode"; then
        result="OK"
        ok "$mode : OK ($(($(date +%s) - start)) s) -> $RUN"
    else
        result="ÉCHEC"
        overall=1
        fail "$mode : ÉCHEC ($(($(date +%s) - start)) s) -> $RUN"
    fi
    summary+=("$(printf '%-10s %-6s %4ss  %s' "$mode" "$result" "$(($(date +%s) - start))" "$RUN")")
done

if [[ ${#summary[@]} -gt 1 ]]; then
    echo >&2
    printf '%s\n' "${summary[@]}" >&2
fi
if [[ $OPEN -eq 1 ]]; then
    target="$RUN/report.html"
    [[ $MODE == coverage ]] && target="$RUN/coverage/index.html"
    xdg-open "$target" >/dev/null 2>&1 || open "$target" >/dev/null 2>&1 || true
fi
exit "$overall"

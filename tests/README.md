# tests/

Tests d'ArthurP : GoogleTest pour le C++, un script Python pour piloter le vrai binaire,
le tout enregistré dans CTest. La stratégie (pourquoi ces tests, ce qu'ils garantissent)
est dans [`docs/testing.md`](../docs/testing.md).

## Lancer les tests

```bash
tests/run.sh               # tout sauf le perft long : 685 tests, ~10 s
tests/run.sh quick         # unitaires + UCI en mémoire, ~3 s : pour itérer
tests/run.sh long          # + perft complet sur 25 positions (~1,6 milliard de nœuds)
tests/run.sh asan          # Debug + AddressSanitizer + UndefinedBehaviorSanitizer
tests/run.sh tsan          # ThreadSanitizer : thread de recherche, stop, quit
tests/run.sh valgrind      # memcheck
tests/run.sh coverage      # couverture ligne / branche, rapport HTML gcovr
tests/run.sh mutation      # mutation testing : les tests attrapent-ils des bugs injectés ?
tests/run.sh every         # all + asan + tsan + coverage, tableau récapitulatif

tests/run.sh -R Perft      # filtre ctest (regex sur le nom)
tests/run.sh all --open    # ouvre le rapport HTML à la fin
```

Chaque run écrit dans `tests/results/<mode>-<date>/` (lien `<mode>-latest`) :
`report.html` (résumé, échecs avec leur sortie, tests les plus lents), `junit.xml`
(format lu par la CI et les IDE), `ctest.log`, et pour `coverage` le dossier
`coverage/index.html`.

Sans le script, avec les presets CMake :

```bash
cmake --workflow --preset test          # configure + build + ctest
ctest --preset unit                     # par catégorie : unit, perft, uci, test-long...
ctest --preset test -L integration
ctest --preset test -R 'unit\.MoveGen'  # par nom
build-test/tests/ArthurP_tests --gtest_filter='Search*'   # binaire GoogleTest direct
```

## Organisation

| Dossier         | Binaire               | Label CTest   | Tests | Contenu                                                             |
| --------------- | --------------------- | ------------- | ----: | ------------------------------------------------------------------- |
| `unit/`         | `ArthurP_tests`       | `unit`        |   217 | un fichier par module (voir ci-dessous)                             |
| `perft/`        | `ArthurP_perft_tests` | `perft`       |   402 | perft paramétré sur `data/*.epd`                                    |
| `perft/` (long) | `ArthurP_perft_long`  | `long`        |    23 | les mêmes positions à pleine profondeur (`-DARTHURP_LONG_TESTS=ON`) |
| `uci/`          | `ArthurP_uci_tests`   | `uci`         |    46 | protocole UCI en mémoire (stdin/stdout redirigés)                   |
| `integration/`  | `uci_integration.py`  | `integration` |    20 | le vrai binaire piloté par un pipe, comme une GUI                   |
| `support/`      |                       |               |       | utilitaires partagés                                                |
| `data/`         |                       |               |       | positions de référence                                              |

### `unit/`

| Fichier                                  | Ce qui est vérifié                                                                                                                                                                              |
| ---------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `TypesTest`                              | cases, bitboards, itérateur de cases, pièces, valeurs, descripteurs de roque, `moveToText`                                                                                                      |
| `AttacksTest`                            | tables cavalier / roi / pion (comptes exacts, symétries), rayons ; attaques glissantes comparées à une implémentation naïve sur 2000 occupations aléatoires                                     |
| `BitboardTest`                           | FEN (lecture, droits incohérents) ; `makeMove` pour chaque type de coup ; partie de l'Opéra rejouée jusqu'à la FEN finale ; invariants (`isConsistent`) sur 200 parties aléatoires              |
| `MoveGeneratorTest`                      | nombres de coups, doublons, pions, en passant (y compris clouage horizontal et prise du pion qui fait échec), clouages, parades d'échec, échec double, mat et pat, roques, `GenFlags`           |
| `PerftFunctionTest`                      | `perft` / `divide` : cas limites et invariance par symétrie des couleurs                                                                                                                        |
| `EvalTest`                               | symétrie miroir, matériel, valeurs exactes, paire de fous, phase de jeu, jamais dans la zone des scores de mat                                                                                  |
| `SearchTest`                             | mats trouvés (dont 4 positions WAC), horizon, côté maté, tactiques simples ; **alpha-bêta = minimax** aux profondeurs 1 à 3 ; élagage effectif ; limites (stop, nœuds, deadline) ; déterminisme |
| `TimeManagerTest`                        | budget pour `movetime` et la pendule ; propriété sur une grille : jamais plus que le temps restant                                                                                              |
| `EngineTest`                             | API `Engine` : position, coups légaux, `search` (info, mat, limites, stop asynchrone)                                                                                                           |
| `PropertyTest`                           | 300 parties aléatoires de 200 demi-coups : légalité, trait, matériel, en passant, roques, rois, symétrie miroir                                                                                 |
| `BenchTest`, `LoggerTest`, `HelpersTest` | bench déterministe, logger thread-safe, `splitString`                                                                                                                                           |

### `data/`

- `perft.epd` : 25 positions (les 6 de la Chess Programming Wiki, leurs miroirs, les
  positions pièges de Peter Ellis Jones, des cas en passant / roque / promotion), avec
  les comptes à chaque profondeur. Format : `FEN ;D1 20 ;D2 400 ... ;id "nom"`.
- `perft_random.epd` : 150 positions tirées de parties aléatoires (graine fixe), comptes
  D1 à D3 calculés par Stockfish. Régénération : `tools/perft_diff.py --generate tests/data/perft_random.epd --random 150`.

La suite rapide garde les profondeurs jusqu'à 5 M de nœuds (`ARTHURP_PERFT_MAX_NODES`
pour changer la limite) ; la suite longue fait le reste.

## Ajouter un test

1. Choisir le fichier du module dans `unit/` (ou en créer un et l'ajouter dans
   `CMakeLists.txt`, liste `ArthurP_tests`).
2. Les helpers de `support/TestUtils.hpp` évitent la plomberie :
   `fromFen`, `legalMoveTexts(board)` (coups triés en texte UCI), `playMoves(board, {"e2e4", ...})`,
   `mirrorFen`, `randomPositions(n, seed)`, `CoutCapture` / `CinFeed` pour le protocole.
3. Pour une nouvelle position perft : ajouter une ligne à `data/perft.epd` avec les
   comptes de Stockfish (`go perft N` dans Stockfish, ou `tools/perft_diff.py`).
4. Pour un nouveau scénario d'intégration : une fonction décorée par `@scenario` dans
   `integration/uci_integration.py` ; CTest la découvre à la configuration
   (`integration.<nom_de_la_fonction>`).

Un bug corrigé = un test qui l'aurait attrapé (et, si c'est un bug de logique du moteur,
un mutant dans `mutation.py`).

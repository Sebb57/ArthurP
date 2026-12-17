/**
 * @file EvalTest.cpp
 * @brief static evaluation: symmetry, sign convention, material, tapering (eval/Eval.hpp)
 *
 * @author Seb
 * @date 2026-12-11
**/

#include "TestUtils.hpp"
#include "engine/Bitboard.hpp"
#include "engine/Types.hpp"
#include "engine/search/Search.hpp"
#include "engine/search/SearchTypes.hpp"
#include "eval/Eval.hpp"
#include <gtest/gtest.h>
#include <cstdlib>
#include <string>

using namespace engine;
using eval::Evaluator;
using testutils::fromFen;

namespace {

int evaluate(std::string_view fen)
{
    return Evaluator::evaluate(fromFen(fen));
}

// same position with the other side to move
std::string flipSide(std::string_view fen)
{
    std::string flipped{fen};
    const std::size_t pos = flipped.find(' ');

    flipped[pos + 1] = flipped[pos + 1] == 'w' ? 'b' : 'w';
    return flipped;
}

} // namespace

TEST(Evaluation, StartPositionIsBalanced)
{
    EXPECT_EQ(evaluate(testutils::STARTPOS), 0);
}

TEST(Evaluation, IsFromTheSideToMovePerspective)
{
    for (const std::string_view fen : testutils::referencePositions())
        EXPECT_EQ(evaluate(fen), -evaluate(flipSide(fen))) << fen;
}

TEST(Evaluation, IsSymmetricUnderColorMirroring)
{
    // the mirrored position is the same for the other color: same score for the side to move
    for (const std::string_view fen : testutils::referencePositions())
        EXPECT_EQ(evaluate(fen), evaluate(testutils::mirrorFen(fen))) << fen;
    for (const Bitboard& board : testutils::randomPositions(300, 31)) {
        const std::string fen = testutils::toFen(board);
        ASSERT_EQ(Evaluator::evaluate(board), evaluate(testutils::mirrorFen(fen))) << fen;
    }
}

TEST(Evaluation, ExtraMaterialIsGood)
{
    // same position without the black queen, then without a black knight
    const int balanced = evaluate(testutils::STARTPOS);

    EXPECT_GT(evaluate("rnb1kbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"), balanced + 800);
    EXPECT_GT(evaluate("r1bqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"), balanced + 250);
    EXPECT_LT(evaluate("rnb1kbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR b KQkq - 0 1"), balanced - 800);
}

TEST(Evaluation, MaterialOrderIsRespected)
{
    // a queen up beats a rook up beats a minor piece up beats a pawn up (kings + one piece)
    const int queen = evaluate("4k3/8/8/8/8/8/8/3QK3 w - - 0 1");
    const int rook = evaluate("4k3/8/8/8/8/8/8/3RK3 w - - 0 1");
    const int bishop = evaluate("4k3/8/8/8/8/8/8/3BK3 w - - 0 1");
    const int pawn = evaluate("4k3/8/8/8/8/8/3P4/4K3 w - - 0 1");

    EXPECT_GT(queen, rook);
    EXPECT_GT(rook, bishop);
    EXPECT_GT(bishop, pawn);
    EXPECT_GT(pawn, 0);
}

TEST(Evaluation, PureEndgameUsesEndgameTables)
{
    // phase 0 (no piece): pawn 100 + PAWN_ENDGAME[e2] (0), kings e1/e8 cancel out (-30 each side)
    EXPECT_EQ(evaluate("4k3/8/8/8/8/8/4P3/4K3 w - - 0 1"), 100);
    EXPECT_EQ(evaluate("4k3/8/8/8/8/8/4P3/4K3 b - - 0 1"), -100);
}

TEST(Evaluation, BishopPairGoldenValue)
{
    // phase 2: mg = 2*(330-10) + 30 = 670, eg = 2*(330-10) + 50 + (-30 + 30) = 690
    // tapered: (670*2 + 690*22) / 24 = 688
    EXPECT_EQ(evaluate("4k3/8/8/8/8/8/8/2B1KB2 w - - 0 1"), 688);
}

TEST(Evaluation, SingleBishopGetsNoPairBonus)
{
    // phase 1: mg = eg = 330 - 10 (c1), kings cancel out: no bonus with one bishop
    // (found by tests/mutation.py: `popcount >= 1` used to survive)
    EXPECT_EQ(evaluate("4k3/8/8/8/8/8/8/2B1K3 w - - 0 1"), 320);
    EXPECT_EQ(evaluate("2b1k3/8/8/8/8/8/8/4K3 b - - 0 1"), 320);
}

TEST(Evaluation, BishopPairBeatsBishopAndKnight)
{
    // two bishops vs bishop + knight on the same squares: the pair bonus must show
    const int pair = evaluate("4k3/8/8/8/8/8/8/2B1KB2 w - - 0 1");
    const int mixed = evaluate("4k3/8/8/8/8/8/8/2B1KN2 w - - 0 1");

    EXPECT_GT(pair - mixed, 0);
}

TEST(Evaluation, AdvancedPassedPawnIsBetterInTheEndgame)
{
    EXPECT_GT(evaluate("4k3/8/4P3/8/8/8/8/4K3 w - - 0 1"), evaluate("4k3/8/8/8/8/4P3/8/4K3 w - - 0 1"));
}

TEST(Evaluation, CentralKnightBeatsRimKnight)
{
    EXPECT_GT(evaluate("4k3/8/8/8/4N3/8/8/4K3 w - - 0 1"), evaluate("4k3/8/8/8/8/8/8/N3K3 w - - 0 1"));
}

TEST(Evaluation, CastledKingIsSaferInTheMiddlegame)
{
    // same material: king g1 + rook f1 (castled) vs king e1 + rook h1
    EXPECT_GT(evaluate("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQ1RK1 w kq - 0 1"),
              evaluate("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQK2R w KQkq - 0 1"));
}

TEST(Evaluation, KingCentralizesInTheEndgame)
{
    EXPECT_GT(evaluate("8/8/8/4k3/8/8/8/K7 b - - 0 1"), evaluate("k7/8/8/8/8/8/8/4K3 b - - 0 1"));
}

TEST(Evaluation, TableIndexMirrorsRanksForWhite)
{
    for (Square sq = 0; sq < SQUARE_COUNT; ++sq) {
        const Square mirrored = makeSquare(fileOf(sq), 7 - rankOf(sq));
        EXPECT_EQ(eval::detail::tableIndex(WHITE, sq), eval::detail::tableIndex(BLACK, mirrored));
    }
}

TEST(Evaluation, StartPositionIsFullMiddlegamePhase)
{
    int phase = 0;
    const Bitboard board;

    for (const Square sq : squaresOf(board.getOccupied()))
        phase += eval::detail::PHASE_WEIGHTS[pieceType(board.getPieceAt(sq))];
    EXPECT_EQ(phase, eval::detail::MAX_PHASE);
}

TEST(Evaluation, PhaseIsCappedAfterPromotions)
{
    // 4 extra white queens: raw phase 40 > MAX_PHASE. The score must be the pure midgame
    // score, not an extrapolation beyond it (found by tests/mutation.py: phase-not-clamped)
    const Bitboard board = fromFen("rnbqkbnr/pppppppp/8/8/8/8/QQQQPPPP/RNBQKBNR w KQkq - 0 1");
    int midgame = 0;

    for (const Square sq : squaresOf(board.getOccupied())) {
        const Piece piece = board.getPieceAt(sq);
        const Color color = pieceColor(piece);
        const int sign = color == WHITE ? 1 : -1;
        midgame += sign * (pieceValue(piece) + eval::detail::MIDGAME_TABLES[pieceType(piece)][eval::detail::tableIndex(color, sq)]);
    }
    // both sides keep their bishop pair: the bonuses cancel out
    EXPECT_EQ(Evaluator::evaluate(board), midgame);
}

TEST(Evaluation, NeverReachesTheMateScoreRange)
{
    // a static score must never be mistaken for a mate by mateIn()
    for (const Bitboard& board : testutils::randomPositions(500, 32)) {
        const int score = Evaluator::evaluate(board);
        ASSERT_LT(std::abs(score), search::MATE - MAX_DEPTH) << testutils::toFen(board);
        ASSERT_FALSE(search::mateIn(score).has_value());
    }
    EXPECT_LT(evaluate("QQQQKQQQ/QQQQQQQQ/QQQQQQQQ/QQQQQQQQ/8/8/8/7k w - - 0 1"), search::MATE - MAX_DEPTH);
}

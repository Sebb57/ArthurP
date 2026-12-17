/**
 * @file SearchTest.cpp
 * @brief alpha-beta search: mates, tactics, equivalence with plain minimax, limits (engine/search/Search.hpp)
 *
 * @author Seb
 * @date 2026-12-11
**/

#include "TestUtils.hpp"
#include "engine/Bitboard.hpp"
#include "engine/Types.hpp"
#include "engine/moveGeneration/MoveGenerator.hpp"
#include "engine/search/Search.hpp"
#include "engine/search/SearchTypes.hpp"
#include "eval/Eval.hpp"
#include <gtest/gtest.h>
#include <ostream>
#include <algorithm>
#include <atomic>
#include <optional>
#include <string>
#include <vector>

using namespace engine;
using engine::search::INF;
using engine::search::MATE;
using engine::search::mateIn;
using testutils::fromFen;

namespace {

struct RootResult {
    std::optional<Move> move;
    int score = -INF;
    std::uint64_t nodes = 0;
    bool aborted = false;
};

RootResult searchAtDepth(const Bitboard& board, int depth, bool stopped = false)
{
    const eval::Evaluator evaluator;
    std::atomic<bool> stop = stopped;
    search::SearchContext ctx{.eval = &evaluator, .stopRequested = &stop, .deadline = std::nullopt, .maxNodes = std::nullopt};
    RootResult result;

    result.move = search::searchRoot(board, movegen::generateMoves(board), depth, result.score, ctx);
    result.nodes = ctx.nodes;
    result.aborted = ctx.aborted;
    return result;
}

// textbook minimax without pruning, with the same mate and stalemate scoring as the engine
int minimax(const Bitboard& board, int depth, int ply)
{
    if (depth == 0)
        return eval::Evaluator::evaluate(board);
    const std::vector<Move> moves = movegen::generateMoves(board);
    if (moves.empty())
        return movegen::isInCheck(board, board.getSideToMove()) ? -MATE + ply : 0;

    int best = -INF;
    for (const Move& move : moves) {
        Bitboard next = board;
        next.makeMove(move);
        best = std::max(best, -minimax(next, depth - 1, ply + 1));
    }
    return best;
}

int minimaxRoot(const Bitboard& board, int depth)
{
    int best = -INF;

    for (const Move& move : movegen::generateMoves(board)) {
        Bitboard next = board;
        next.makeMove(move);
        best = std::max(best, -minimax(next, depth - 1, 1));
    }
    return best;
}

bool isCheckmate(const Bitboard& board)
{
    return movegen::generateMoves(board).empty() && movegen::isInCheck(board, board.getSideToMove());
}

} // namespace

// --- Mate score conversion ---------------------------------------------------

TEST(MateIn, ConvertsPliesToMoves)
{
    EXPECT_EQ(mateIn(MATE - 1), 1) << "mate on our first move";
    EXPECT_EQ(mateIn(MATE - 3), 2);
    EXPECT_EQ(mateIn(MATE - 5), 3);
    EXPECT_EQ(mateIn(-(MATE - 2)), -1) << "mated after our move";
    EXPECT_EQ(mateIn(-(MATE - 4)), -2);
    EXPECT_EQ(mateIn(-MATE), 0) << "already mated";
}

TEST(MateIn, RegularScoresAreNotMates)
{
    EXPECT_FALSE(mateIn(0).has_value());
    EXPECT_FALSE(mateIn(950).has_value());
    EXPECT_FALSE(mateIn(-30000).has_value());
    EXPECT_FALSE(mateIn(MATE - MAX_DEPTH - 1).has_value());
    EXPECT_TRUE(mateIn(MATE - MAX_DEPTH).has_value()) << "boundary: deepest representable mate";
}

// --- Mates -------------------------------------------------------------------

struct MateCase {
    const char* name;
    const char* fen;
    int moves;
    const char* bestMove; // nullptr when several moves mate
};

// without it, GoogleTest prints the raw bytes of the struct, padding included (valgrind flags it)
void PrintTo(const MateCase& mate, std::ostream* os)
{
    *os << mate.name << " (mate in " << mate.moves << ")";
}

class FindsMate : public testing::TestWithParam<MateCase> {};

TEST_P(FindsMate, AtTheRequiredDepth)
{
    const MateCase& c = GetParam();
    const Bitboard board = fromFen(c.fen);
    const RootResult result = searchAtDepth(board, 2 * c.moves);

    ASSERT_TRUE(result.move.has_value());
    EXPECT_EQ(result.score, MATE - (2 * c.moves - 1));
    EXPECT_EQ(mateIn(result.score), c.moves);
    if (c.bestMove != nullptr) {
        EXPECT_EQ(moveToText(*result.move), c.bestMove);
    }
    if (c.moves == 1) {
        Bitboard next = board;
        next.makeMove(*result.move);
        EXPECT_TRUE(isCheckmate(next)) << moveToText(*result.move) << " does not mate";
    }
}

INSTANTIATE_TEST_SUITE_P(Search, FindsMate, testing::Values(
    MateCase{"BackRank", "6k1/5ppp/8/8/8/8/5PPP/R5K1 w - - 0 1", 1, "a1a8"},
    MateCase{"BackRankBlack", "1r4k1/5ppp/8/8/8/8/5PPP/6K1 b - - 0 1", 1, "b8b1"},
    MateCase{"Smothered", "6rk/6pp/7N/8/8/8/8/6K1 w - - 0 1", 1, "h6f7"},
    MateCase{"QueenAndKing", "7k/5Q2/6K1/8/8/8/8/8 w - - 0 1", 1, nullptr},
    MateCase{"Wac001", "2rr3k/pp3pp1/1nnqbN1p/3pN3/2pP4/2P3Q1/PPB4P/R4RK1 w - - 0 1", 2, "g3g6"},
    MateCase{"Wac004", "r1bq2rk/pp3pbp/2p1p1pQ/7P/3P4/2PB1N2/PP3PPR/2KR4 w - - 0 1", 2, "h6h7"},
    MateCase{"Wac005Black", "5k2/6pp/p1qN4/1p1p4/3P4/2PKP2Q/PP3r2/3R4 b - - 0 1", 2, "c6c4"},
    MateCase{"Wac012Black", "4k1r1/2p3r1/1pR1p3/3pP2p/3P2qP/P4N2/1PQ4P/5R1K b - - 0 1", 2, "g4f3"}
), [](const testing::TestParamInfo<MateCase>& info) { return std::string(info.param.name); });

TEST(Search, MateInOneIsNotSeenAtDepthOne)
{
    // depth 1 only evaluates the resulting positions statically: documents the horizon
    const RootResult result = searchAtDepth(fromFen("6k1/5ppp/8/8/8/8/5PPP/R5K1 w - - 0 1"), 1);

    EXPECT_FALSE(mateIn(result.score).has_value());
}

TEST(Search, MatedSideGetsTheMatedScore)
{
    // black to move, every move allows Qg7# or similar: the score must be "mated in 1"
    const RootResult result = searchAtDepth(fromFen("7k/8/5QK1/8/8/8/8/8 b - - 0 1"), 3);

    ASSERT_TRUE(result.move.has_value());
    EXPECT_EQ(mateIn(result.score), -1);
}

// --- Tactics -----------------------------------------------------------------

TEST(Search, CapturesAHangingQueen)
{
    for (const int depth : {1, 2, 3}) {
        const RootResult result = searchAtDepth(fromFen("4k3/8/8/3q4/8/8/8/3QK3 w - - 0 1"), depth);
        ASSERT_TRUE(result.move.has_value());
        EXPECT_EQ(moveToText(*result.move), "d1d5") << "depth " << depth;
        EXPECT_GT(result.score, 800);
    }
}

TEST(Search, DoesNotTakeAPoisonedPawnAtDepthTwo)
{
    // Qxb7?? loses the queen to Rxb7 one ply later
    const RootResult result = searchAtDepth(fromFen("1r2k3/1p6/8/8/8/8/8/1Q2K3 w - - 0 1"), 2);

    ASSERT_TRUE(result.move.has_value());
    EXPECT_NE(moveToText(*result.move), "b1b7");
}

TEST(Search, DefendsAgainstBackRankMate)
{
    // black threatens Re1#: after white's move, black must not have a mate in one
    const Bitboard board = fromFen("4r1k1/5ppp/8/8/8/8/R4PPP/6K1 w - - 0 1");
    const RootResult result = searchAtDepth(board, 3);

    ASSERT_TRUE(result.move.has_value());
    Bitboard next = board;
    next.makeMove(*result.move);
    EXPECT_NE(searchAtDepth(next, 2).score, MATE - 1) << moveToText(*result.move) << " allows Re1#";
}

// --- Alpha-beta correctness --------------------------------------------------

TEST(AlphaBeta, ReturnsTheMinimaxScore)
{
    // pruning must never change the root score, only the number of nodes
    std::vector<Bitboard> positions;
    for (const std::string_view fen : testutils::referencePositions())
        positions.push_back(fromFen(fen));
    for (const Bitboard& board : testutils::randomPositions(12, 41))
        positions.push_back(board);
    positions.push_back(fromFen("7k/5Q2/6K1/8/8/8/8/8 w - - 0 1")); // mates and stalemates in the tree
    positions.push_back(fromFen("8/8/8/8/8/4k3/4p3/3K4 w - - 0 1"));

    for (const Bitboard& board : positions) {
        if (movegen::generateMoves(board).empty())
            continue;
        for (const int depth : {1, 2, 3})
            ASSERT_EQ(searchAtDepth(board, depth).score, minimaxRoot(board, depth)) << testutils::toFen(board) << " depth " << depth;
    }
}

TEST(AlphaBeta, PrunesComparedToMinimax)
{
    // depth 4 from the start: minimax visits every node of perft 1..4 (20 + 400 + 8902 + 197281)
    const RootResult result = searchAtDepth(Bitboard{}, 4);

    EXPECT_LT(result.nodes, 206603U);
}

// --- Limits ------------------------------------------------------------------

TEST(SearchLimits, StopRequestedBeforeStartAbortsImmediately)
{
    const RootResult result = searchAtDepth(Bitboard{}, 5, true);

    EXPECT_TRUE(result.aborted);
    EXPECT_FALSE(result.move.has_value());
    EXPECT_EQ(result.nodes, 0U);
}

TEST(SearchLimits, NodeLimitIsCheckedEveryThousandNodes)
{
    const eval::Evaluator evaluator;
    std::atomic<bool> stop = false;
    search::SearchContext ctx{.eval = &evaluator, .stopRequested = &stop, .deadline = std::nullopt, .maxNodes = 3000};
    int score = -INF;
    const Bitboard board = fromFen(testutils::KIWIPETE);

    (void)search::searchRoot(board, movegen::generateMoves(board), 6, score, ctx);
    EXPECT_TRUE(ctx.aborted);
    EXPECT_GE(ctx.nodes, 3000U);
    EXPECT_LE(ctx.nodes, 3000U + search::CHECK_INTERVAL_MASK + 1);
}

TEST(SearchLimits, ExpiredDeadlineAborts)
{
    const eval::Evaluator evaluator;
    std::atomic<bool> stop = false;
    search::SearchContext ctx{.eval = &evaluator, .stopRequested = &stop, .deadline = std::chrono::steady_clock::now(), .maxNodes = std::nullopt};
    int score = -INF;

    (void)search::searchRoot(Bitboard{}, movegen::generateMoves(Bitboard{}), 8, score, ctx);
    EXPECT_TRUE(ctx.aborted);
}

TEST(SearchLimits, SameSearchTwiceGivesTheSameResult)
{
    const Bitboard board = fromFen(testutils::POSITION_6);
    const RootResult first = searchAtDepth(board, 4);
    const RootResult second = searchAtDepth(board, 4);

    EXPECT_EQ(first.move, second.move);
    EXPECT_EQ(first.score, second.score);
    EXPECT_EQ(first.nodes, second.nodes);
}

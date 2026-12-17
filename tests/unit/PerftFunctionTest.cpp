/**
 * @file PerftFunctionTest.cpp
 * @brief perft() and divide() themselves; the reference node counts live in tests/perft
 *
 * @author Seb
 * @date 2026-12-11
**/

#include "TestUtils.hpp"
#include "engine/Bitboard.hpp"
#include "engine/Perft.hpp"
#include "engine/Types.hpp"
#include "engine/moveGeneration/MoveGenerator.hpp"
#include <gtest/gtest.h>
#include <cstdint>
#include <numeric>
#include <vector>

using namespace engine;
using testutils::fromFen;

TEST(PerftFunction, DepthZeroOrLessCountsTheRootOnly)
{
    const Bitboard board;

    EXPECT_EQ(perft(board, 0), 1U);
    EXPECT_EQ(perft(board, -3), 1U);
}

TEST(PerftFunction, DepthOneIsTheNumberOfLegalMoves)
{
    for (const Bitboard& board : testutils::randomPositions(100, 21))
        EXPECT_EQ(perft(board, 1), movegen::generateMoves(board).size());
}

TEST(PerftFunction, CheckmateHasNoChildren)
{
    Bitboard board;

    testutils::playMoves(board, {"f2f3", "e7e5", "g2g4", "d8h4"});
    EXPECT_EQ(perft(board, 1), 0U);
    EXPECT_EQ(perft(board, 4), 0U);
    EXPECT_TRUE(divide(board, 3).empty());
}

TEST(Divide, SumsToPerft)
{
    for (const std::string_view fen : testutils::referencePositions()) {
        const Bitboard board = fromFen(fen);
        for (int depth = 1; depth <= 3; ++depth) {
            const std::vector<PerftEntry> entries = divide(board, depth);
            const std::uint64_t sum = std::accumulate(entries.begin(), entries.end(), std::uint64_t{0}, [](std::uint64_t acc, const PerftEntry& e) { return acc + e.nodes; });
            EXPECT_EQ(sum, perft(board, depth)) << fen << " depth " << depth;
        }
    }
}

TEST(Divide, OneEntryPerLegalMoveInGenerationOrder)
{
    const Bitboard board = fromFen(testutils::KIWIPETE);
    const std::vector<Move> moves = movegen::generateMoves(board);
    const std::vector<PerftEntry> entries = divide(board, 1);

    ASSERT_EQ(entries.size(), moves.size());
    for (std::size_t i = 0; i < moves.size(); ++i) {
        EXPECT_EQ(entries[i].move, moves[i]);
        EXPECT_EQ(entries[i].nodes, 1U);
    }
}

TEST(Divide, EntryIsThePerftOfTheChild)
{
    const Bitboard board;

    for (const PerftEntry& entry : divide(board, 3)) {
        Bitboard child = board;
        child.makeMove(entry.move);
        EXPECT_EQ(entry.nodes, perft(child, 2)) << moveToText(entry.move);
    }
}

TEST(Divide, DepthZeroIsEmpty)
{
    EXPECT_TRUE(divide(Bitboard{}, 0).empty());
}

TEST(PerftFunction, IsInvariantUnderColorMirroring)
{
    // swapping colors and flipping the board must not change the tree size
    for (const std::string_view fen : testutils::referencePositions())
        for (int depth = 1; depth <= 3; ++depth)
            EXPECT_EQ(perft(fromFen(fen), depth), perft(fromFen(testutils::mirrorFen(fen)), depth)) << fen;
}

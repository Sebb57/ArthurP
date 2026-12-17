/**
 * @file BenchTest.cpp
 * @brief bench positions and the determinism of the bench signature (engine/Bench.hpp)
 *
 * @author Seb
 * @date 2026-12-11
**/

#include "TestUtils.hpp"
#include "engine/Bench.hpp"
#include "engine/moveGeneration/MoveGenerator.hpp"
#include <gtest/gtest.h>
#include <set>
#include <sstream>
#include <string>

using namespace engine;

TEST(Bench, PositionsAreValidAndDistinct)
{
    std::set<std::string_view> seen;

    ASSERT_GE(bench::positions().size(), 30U);
    for (const std::string_view fen : bench::positions()) {
        const Bitboard board = testutils::fromFen(fen);
        EXPECT_TRUE(board.isConsistent()) << fen;
        EXPECT_FALSE(movegen::generateMoves(board).empty()) << fen << " has no legal move";
        EXPECT_FALSE(movegen::isInCheck(board, ~board.getSideToMove())) << fen << ": the side not to move is in check";
        EXPECT_TRUE(seen.insert(fen).second) << fen << " is duplicated";
    }
}

TEST(Bench, SignatureIsDeterministic)
{
    std::ostringstream first;
    std::ostringstream second;

    const bench::Result a = bench::run(3, first);
    const bench::Result b = bench::run(3, second);
    EXPECT_GT(a.nodes, 0U);
    EXPECT_EQ(a.nodes, b.nodes) << "same depth, same positions: the node count must not change";
    EXPECT_EQ(a.positions, bench::positions().size());
}

TEST(Bench, OutputFormat)
{
    std::ostringstream out;
    const bench::Result result = bench::run(1, out);
    const std::vector<std::string> lines = testutils::splitLines(out.str());

    EXPECT_EQ(testutils::countLinesStartingWith(lines, "Position "), bench::positions().size());
    EXPECT_EQ(testutils::countLinesStartingWith(lines, "Nodes searched: " + std::to_string(result.nodes)), 1U);
    EXPECT_EQ(testutils::countLinesStartingWith(lines, "Nodes/second: "), 1U);
    EXPECT_EQ(testutils::countLinesStartingWith(lines, "Total time (ms): "), 1U);
}

TEST(Bench, DeeperMeansMoreNodes)
{
    std::ostringstream sink;

    EXPECT_LT(bench::run(2, sink).nodes, bench::run(3, sink).nodes);
}

TEST(Bench, NodesPerSecond)
{
    EXPECT_EQ((bench::Result{.nodes = 5000, .timeMs = 1000}.nps()), 5000U);
    EXPECT_EQ((bench::Result{.nodes = 5000, .timeMs = 0}.nps()), 0U) << "no division by zero";
}

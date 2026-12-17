/**
 * @file EngineTest.cpp
 * @brief the Engine facade: position handling, iterative deepening, limits and stop (engine/Engine.hpp)
 *
 * @author Seb
 * @date 2026-12-11
**/

#include "TestUtils.hpp"
#include "engine/Engine.hpp"
#include "engine/Perft.hpp"
#include "engine/Types.hpp"
#include "engine/search/Search.hpp"
#include "engine/search/SearchTypes.hpp"
#include <gtest/gtest.h>
#include <chrono>
#include <future>
#include <string>
#include <thread>
#include <vector>

using namespace engine;
using namespace std::chrono_literals;

namespace {

SearchLimits depthLimit(int depth)
{
    SearchLimits limits;

    limits.depth = depth;
    return limits;
}

bool isLegal(const Engine& engine, const std::string& move)
{
    for (const Move& legal : engine.getLegalMoves())
        if (moveToText(legal) == move)
            return true;
    return false;
}

} // namespace

TEST(Engine, StartsFromTheStartPosition)
{
    const Engine engine;

    EXPECT_EQ(engine.getLegalMoves().size(), 20U);
}

TEST(Engine, LoadFenAndMakeMoveChangeThePosition)
{
    Engine engine;

    engine.loadFen(testutils::KIWIPETE);
    EXPECT_EQ(engine.getLegalMoves().size(), 48U);
    engine.loadFen(testutils::STARTPOS);
    const Move e4 = engine.getLegalMoves()[0];
    engine.makeMove(e4);
    EXPECT_EQ(engine.getLegalMoves().size(), 20U);
}

TEST(Engine, DivideMatchesPerft)
{
    Engine engine;
    std::uint64_t total = 0;

    for (const PerftEntry& entry : engine.divide(4))
        total += entry.nodes;
    EXPECT_EQ(total, 197281U);
}

TEST(Engine, SearchReturnsALegalMove)
{
    Engine engine;

    for (const Bitboard& board : testutils::randomPositions(20, 51)) {
        engine.loadFen(testutils::toFen(board));
        if (engine.getLegalMoves().empty())
            continue;
        const std::string move = engine.search(depthLimit(2));
        EXPECT_TRUE(isLegal(engine, move)) << move << " in " << testutils::toFen(board);
    }
}

TEST(Engine, NoLegalMoveReturnsAnEmptyMove)
{
    Engine engine;

    engine.loadFen("rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3"); // fool's mate
    EXPECT_EQ(engine.search(depthLimit(3)), "");
    engine.loadFen("7k/8/8/8/8/8/5q2/7K w - - 0 1"); // stalemate
    EXPECT_EQ(engine.search(depthLimit(3)), "");
}

TEST(Engine, SingleLegalMoveIsPlayed)
{
    Engine engine;

    engine.loadFen("k7/8/8/8/8/8/1r6/K7 w - - 0 1");
    ASSERT_EQ(engine.getLegalMoves().size(), 1U);
    EXPECT_EQ(engine.search(depthLimit(6)), "a1b2");
}

TEST(Engine, IterativeDeepeningReportsEveryDepth)
{
    Engine engine;
    std::vector<SearchInfo> infos;

    (void)engine.search(depthLimit(4), [&infos](const SearchInfo& info) { infos.push_back(info); });
    ASSERT_EQ(infos.size(), 4U);
    for (std::size_t i = 0; i < infos.size(); ++i) {
        EXPECT_EQ(infos[i].depth, static_cast<int>(i) + 1);
        if (i > 0) {
            EXPECT_GT(infos[i].nodes, infos[i - 1].nodes) << "nodes are cumulative";
        }
        EXPECT_FALSE(infos[i].mateIn.has_value());
        EXPECT_GE(infos[i].timeMs, 0);
    }
}

TEST(Engine, StopsDeepeningOnceAMateIsFound)
{
    Engine engine;
    std::vector<SearchInfo> infos;

    engine.loadFen("6k1/5ppp/8/8/8/8/5PPP/R5K1 w - - 0 1");
    const std::string move = engine.search(depthLimit(10), [&infos](const SearchInfo& info) { infos.push_back(info); });
    EXPECT_EQ(move, "a1a8");
    ASSERT_FALSE(infos.empty());
    EXPECT_EQ(infos.back().mateIn, 1);
    EXPECT_LT(infos.back().depth, 10);
}

TEST(Engine, DepthIsClampedToAtLeastOne)
{
    Engine engine;
    std::vector<SearchInfo> infos;

    (void)engine.search(depthLimit(0), [&infos](const SearchInfo& info) { infos.push_back(info); });
    ASSERT_EQ(infos.size(), 1U);
    EXPECT_EQ(infos[0].depth, 1);
}

TEST(Engine, NodeLimitStopsTheSearch)
{
    Engine engine;
    SearchLimits limits;
    std::uint64_t nodes = 0;

    limits.nodes = 20000;
    engine.loadFen(testutils::KIWIPETE);
    const std::string move = engine.search(limits, [&nodes](const SearchInfo& info) { nodes = info.nodes; });
    EXPECT_TRUE(isLegal(engine, move));
    EXPECT_LE(nodes, 20000U + search::CHECK_INTERVAL_MASK + 1);
}

TEST(Engine, MoveTimeIsRespected)
{
    Engine engine;
    SearchLimits limits;

    limits.moveTime = 200;
    engine.loadFen(testutils::KIWIPETE);
    const auto start = std::chrono::steady_clock::now();
    const std::string move = engine.search(limits);
    const auto elapsed = std::chrono::steady_clock::now() - start;

    EXPECT_TRUE(isLegal(engine, move));
    EXPECT_LT(elapsed, 1500ms) << "generous bound for slow CI machines and sanitizers";
}

TEST(Engine, ClockBudgetIsRespected)
{
    Engine engine;
    SearchLimits limits;

    limits.time[WHITE] = 3000;
    limits.time[BLACK] = 3000;
    const auto start = std::chrono::steady_clock::now();
    const std::string move = engine.search(limits);

    EXPECT_TRUE(isLegal(engine, move));
    EXPECT_LT(std::chrono::steady_clock::now() - start, 1500ms) << "3s on the clock: about 200ms per move";
}

TEST(Engine, StopFromAnotherThreadEndsAnInfiniteSearch)
{
    Engine engine;
    SearchLimits limits;

    limits.infinite = true;
    engine.loadFen(testutils::KIWIPETE);
    auto result = std::async(std::launch::async, [&engine, &limits] { return engine.search(limits); });
    std::this_thread::sleep_for(100ms);
    EXPECT_EQ(result.wait_for(0ms), std::future_status::timeout) << "an infinite search must not end on its own";

    engine.stop();
    ASSERT_EQ(result.wait_for(5s), std::future_status::ready) << "stop() did not end the search";
    EXPECT_TRUE(isLegal(engine, result.get()));
}

TEST(Engine, ClearStopAllowsTheNextSearch)
{
    Engine engine;
    int deepest = 0;

    engine.stop();
    (void)engine.search(depthLimit(3), [&deepest](const SearchInfo& info) { deepest = info.depth; });
    EXPECT_EQ(deepest, 0) << "a pending stop aborts the search before depth 1 completes";

    engine.clearStop();
    (void)engine.search(depthLimit(3), [&deepest](const SearchInfo& info) { deepest = info.depth; });
    EXPECT_EQ(deepest, 3);
}

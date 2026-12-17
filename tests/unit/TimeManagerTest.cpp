/**
 * @file TimeManagerTest.cpp
 * @brief time budget from the UCI clock parameters (engine/search/TimeManager.hpp)
 *
 * @author Seb
 * @date 2026-12-11
**/

#include "engine/Types.hpp"
#include "engine/search/SearchTypes.hpp"
#include "engine/search/TimeManager.hpp"
#include <gtest/gtest.h>
#include <cstdint>
#include <optional>

using namespace engine;
using engine::search::computeBudget;
using engine::search::TimeBudget;

namespace {

SearchLimits clock(std::int64_t white, std::int64_t black, std::int64_t inc = 0)
{
    SearchLimits limits;

    limits.time[WHITE] = white;
    limits.time[BLACK] = black;
    limits.increment[WHITE] = inc;
    limits.increment[BLACK] = inc;
    return limits;
}

} // namespace

TEST(TimeManager, NoClockMeansNoBudget)
{
    EXPECT_FALSE(computeBudget(SearchLimits{}, WHITE).has_value());

    SearchLimits depthOnly;
    depthOnly.depth = 5;
    EXPECT_FALSE(computeBudget(depthOnly, WHITE).has_value());
}

TEST(TimeManager, MoveTimeKeepsAnOverheadMargin)
{
    SearchLimits limits;

    limits.moveTime = 1000;
    const std::optional<TimeBudget> budget = computeBudget(limits, WHITE);
    ASSERT_TRUE(budget.has_value());
    EXPECT_EQ(budget->hardMs, 970);
    EXPECT_LT(budget->hardMs, *limits.moveTime);
}

TEST(TimeManager, TinyMoveTimeStillGivesAtLeastOneMillisecond)
{
    SearchLimits limits;

    limits.moveTime = 5;
    EXPECT_EQ(computeBudget(limits, WHITE)->hardMs, 1);
}

TEST(TimeManager, MoveTimeWinsOverTheClock)
{
    SearchLimits limits = clock(600000, 600000);

    limits.moveTime = 200;
    EXPECT_EQ(computeBudget(limits, WHITE)->hardMs, 170);
}

TEST(TimeManager, SuddenDeathUsesAThirtiethOfTheClock)
{
    const std::optional<TimeBudget> budget = computeBudget(clock(60000, 60000), WHITE);

    ASSERT_TRUE(budget.has_value());
    EXPECT_EQ(budget->softMs, 2000);
    EXPECT_EQ(budget->hardMs, 4000);
}

TEST(TimeManager, IncrementIsAddedAtThreeQuarters)
{
    const std::optional<TimeBudget> budget = computeBudget(clock(60000, 60000, 1000), WHITE);

    EXPECT_EQ(budget->softMs, 2000 + 750);
    EXPECT_EQ(budget->hardMs, 2 * (2000 + 750));
}

TEST(TimeManager, UsesTheClockOfTheSideToMove)
{
    const SearchLimits limits = clock(60000, 3000);

    EXPECT_EQ(computeBudget(limits, WHITE)->softMs, 2000);
    EXPECT_EQ(computeBudget(limits, BLACK)->softMs, 100);
}

TEST(TimeManager, OnlyTheOtherSideHasAClock)
{
    SearchLimits limits;

    limits.time[BLACK] = 1000;
    EXPECT_FALSE(computeBudget(limits, WHITE).has_value());
    EXPECT_TRUE(computeBudget(limits, BLACK).has_value());
}

TEST(TimeManager, MovesToGoSplitsTheRemainingTime)
{
    SearchLimits limits = clock(40000, 40000);

    limits.movesToGo = 10;
    EXPECT_EQ(computeBudget(limits, WHITE)->softMs, 4000);
}

TEST(TimeManager, LastMoveBeforeTimeControlNeverFlags)
{
    SearchLimits limits = clock(5000, 5000);

    limits.movesToGo = 1;
    const TimeBudget budget = *computeBudget(limits, WHITE);
    EXPECT_LE(budget.hardMs, 5000 - 30);
    EXPECT_LE(budget.softMs, budget.hardMs);
}

TEST(TimeManager, ZeroMovesToGoIsTreatedAsOne)
{
    SearchLimits limits = clock(5000, 5000);

    limits.movesToGo = 0;
    EXPECT_EQ(computeBudget(limits, WHITE)->hardMs, 5000 - 30);
}

TEST(TimeManager, NegativeOrEmptyClockGivesAnImmediateAnswer)
{
    // no time left: the search stops at its first check and plays the first legal move
    EXPECT_LE(computeBudget(clock(-500, 1000), WHITE)->hardMs, 1);
    EXPECT_LE(computeBudget(clock(0, 1000), WHITE)->hardMs, 1);
    EXPECT_GE(computeBudget(clock(-500, 1000), WHITE)->hardMs, 0);
}

TEST(TimeManager, BudgetIsAlwaysWithinTheClock)
{
    // property over a grid of clocks, increments and moves-to-go
    for (const std::int64_t time : {1, 10, 50, 100, 1000, 10000, 60000, 600000, 10800000}) {
        for (const std::int64_t inc : {0, 10, 100, 1000, 30000}) {
            for (const int mtg : {0, 1, 2, 5, 40}) {
                SearchLimits limits = clock(time, time, inc);
                if (mtg > 0)
                    limits.movesToGo = mtg;
                const TimeBudget budget = *computeBudget(limits, WHITE);
                ASSERT_GE(budget.hardMs, 0);
                ASSERT_LE(budget.hardMs, std::max<std::int64_t>(time - 30, 1)) << time << "+" << inc << " mtg " << mtg;
                ASSERT_LE(budget.softMs, budget.hardMs);
            }
        }
    }
}

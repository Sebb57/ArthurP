/**
 * @file HelpersTest.cpp
 * @brief string helpers (utils/utils.hpp)
 *
 * @author Seb
 * @date 2026-12-11
**/

#include "utils/utils.hpp"
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <string>
#include <vector>

using testing::ElementsAre;
using testing::IsEmpty;
using utils::Helpers;

TEST(SplitString, SplitsOnEveryDelimiter)
{
    EXPECT_THAT(Helpers::splitString("a,b,c", ","), ElementsAre("a", "b", "c"));
}

TEST(SplitString, KeepsTheLastToken)
{
    EXPECT_THAT(Helpers::splitString("position startpos", " "), ElementsAre("position", "startpos"));
    EXPECT_THAT(Helpers::splitString("single", " "), ElementsAre("single"));
}

TEST(SplitString, AnyCharacterOfTheSetIsADelimiter)
{
    EXPECT_THAT(Helpers::splitString("a b,c", " ,"), ElementsAre("a", "b", "c"));
}

TEST(SplitString, ConsecutiveDelimitersGiveEmptyTokens)
{
    EXPECT_THAT(Helpers::splitString("a,,b", ","), ElementsAre("a", "", "b"));
    EXPECT_THAT(Helpers::splitString("a,", ","), ElementsAre("a", ""));
}

TEST(SplitString, EmptyInputGivesNoToken)
{
    EXPECT_THAT(Helpers::splitString("", ","), IsEmpty());
}

TEST(SplitString, NoDelimiterInTheSetKeepsTheWholeString)
{
    EXPECT_THAT(Helpers::splitString("a,b", ""), ElementsAre("a,b"));
}

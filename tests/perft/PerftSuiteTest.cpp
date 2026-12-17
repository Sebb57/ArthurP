/**
 * @file PerftSuiteTest.cpp
 * @brief move generator checked against perft node counts computed by Stockfish
 *
 * Quick build (label "perft"): every count up to 5M nodes, set ARTHURP_PERFT_MAX_NODES to change it.
 * Long build (label "long", -DARTHURP_LONG_TESTS=ON): every count above that limit.
 *
 * @author Seb
 * @date 2026-12-11
**/

#include "Epd.hpp"
#include "TestUtils.hpp"
#include "engine/Perft.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <string>
#include <vector>

#ifndef ARTHURP_PERFT_LONG
#define ARTHURP_PERFT_LONG 0
#endif

using testutils::PerftCase;

namespace {

constexpr std::uint64_t DEFAULT_QUICK_LIMIT = 5'000'000;
constexpr std::uint64_t MIRROR_LIMIT = 1'000'000;

std::uint64_t quickLimit()
{
    // NOLINTNEXTLINE(concurrency-mt-unsafe): read once, before any test thread
    if (const char* value = std::getenv("ARTHURP_PERFT_MAX_NODES"))
        return std::strtoull(value, nullptr, 10);
    return DEFAULT_QUICK_LIMIT;
}

std::vector<PerftCase> loadCases(const char* file, std::uint64_t maxNodes = std::numeric_limits<std::uint64_t>::max())
{
    const auto records = testutils::readPerftEpd(testutils::dataPath(file));

    if (ARTHURP_PERFT_LONG)
        return testutils::perftCases(records, quickLimit(), maxNodes);
    return testutils::perftCases(records, 0, std::min(quickLimit(), maxNodes));
}

std::string caseName(const testing::TestParamInfo<PerftCase>& info)
{
    std::string name = info.param.id + "_d" + std::to_string(info.param.depth);

    for (char& c : name)
        if (std::isalnum(static_cast<unsigned char>(c)) == 0)
            c = '_';
    return name;
}

} // namespace

// --- Data sanity ---------------------------------------------------------------

TEST(PerftData, ReferenceFilesAreReadable)
{
    for (const char* file : {"perft.epd", "perft_random.epd"}) {
        const auto records = testutils::readPerftEpd(testutils::dataPath(file));
        ASSERT_FALSE(records.empty()) << file;
        for (const auto& record : records) {
            EXPECT_FALSE(record.id.empty()) << record.fen;
            ASSERT_FALSE(record.depths.empty()) << record.id;
            for (std::size_t i = 0; i < record.depths.size(); ++i)
                EXPECT_EQ(record.depths[i].first, static_cast<int>(i) + 1) << record.id << ": depths must start at 1 and be contiguous";
        }
    }
}

// --- Reference positions (CPW + tricky positions) -------------------------------

class PerftReference : public testing::TestWithParam<PerftCase> {};

TEST_P(PerftReference, MatchesStockfish)
{
    const PerftCase& c = GetParam();

    EXPECT_EQ(engine::perft(testutils::fromFen(c.fen), c.depth), c.nodes) << c.id << " depth " << c.depth << "\n  " << c.fen
        << "\n  locate the bug: tools/perft_diff.py --fen \"" << c.fen << "\" -d " << c.depth;
}

INSTANTIATE_TEST_SUITE_P(Positions, PerftReference, testing::ValuesIn(loadCases("perft.epd")), caseName);

// --- Random positions, counts from Stockfish ------------------------------------

class PerftRandom : public testing::TestWithParam<PerftCase> {};
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(PerftRandom);

TEST_P(PerftRandom, MatchesStockfish)
{
    const PerftCase& c = GetParam();

    EXPECT_EQ(engine::perft(testutils::fromFen(c.fen), c.depth), c.nodes) << c.id << "\n  " << c.fen
        << "\n  locate the bug: tools/perft_diff.py --fen \"" << c.fen << "\" -d " << c.depth;
}

#if !ARTHURP_PERFT_LONG
// depth 3 only: depths 1 and 2 are prefixes of it
INSTANTIATE_TEST_SUITE_P(Stockfish, PerftRandom, testing::ValuesIn([] {
    std::vector<PerftCase> cases = loadCases("perft_random.epd");
    std::erase_if(cases, [](const PerftCase& c) { return c.depth != 3; });
    return cases;
}()), caseName);
#endif

// --- Color symmetry: the mirrored position has the same tree ---------------------

class PerftMirrored : public testing::TestWithParam<PerftCase> {};
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(PerftMirrored);

TEST_P(PerftMirrored, SameCountWithColorsSwapped)
{
    const PerftCase& c = GetParam();

    EXPECT_EQ(engine::perft(testutils::fromFen(testutils::mirrorFen(c.fen)), c.depth), c.nodes) << testutils::mirrorFen(c.fen);
}

#if !ARTHURP_PERFT_LONG
INSTANTIATE_TEST_SUITE_P(Positions, PerftMirrored, testing::ValuesIn(loadCases("perft.epd", MIRROR_LIMIT)), caseName);
#endif

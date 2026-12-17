/**
 * @file AttacksTest.cpp
 * @brief attack tables and sliding attacks (engine/moveGeneration/Attacks.hpp)
 *
 * @author Seb
 * @date 2026-12-11
**/

#include "TestUtils.hpp"
#include "engine/Types.hpp"
#include "engine/moveGeneration/Attacks.hpp"
#include <gtest/gtest.h>
#include <bit>
#include <cstdint>
#include <random>

using namespace engine;
using namespace engine::movegen;

namespace {

bitboardType squares(std::initializer_list<Square> list)
{
    bitboardType bb = 0;

    for (const Square sq : list)
        setBit(bb, sq);
    return bb;
}

} // namespace

// --- step / shift ------------------------------------------------------------

TEST(Step, StaysOnBoardOrReturnsNoSquare)
{
    EXPECT_EQ(step(E4, NORTH), E5);
    EXPECT_EQ(step(E4, SOUTH_WEST), D3);
    EXPECT_EQ(step(H4, EAST), NO_SQUARE) << "no wrap from the h-file to the a-file";
    EXPECT_EQ(step(A4, WEST), NO_SQUARE);
    EXPECT_EQ(step(E8, NORTH), NO_SQUARE);
    EXPECT_EQ(step(E1, SOUTH), NO_SQUARE);
}

TEST(Shift, NeverWrapsAroundFiles)
{
    EXPECT_EQ(shift<EAST>(fileBB(7)), 0ULL);
    EXPECT_EQ(shift<WEST>(fileBB(0)), 0ULL);
    EXPECT_EQ(shift<NORTH_EAST>(fileBB(7)), 0ULL);
    EXPECT_EQ(shift<SOUTH_WEST>(fileBB(0)), 0ULL);
    EXPECT_EQ(shift<EAST>(fileBB(3)), fileBB(4));
    EXPECT_EQ(shift<WEST>(fileBB(3)), fileBB(2));
}

TEST(Shift, DropsBitsLeavingTheBoardVertically)
{
    EXPECT_EQ(shift<NORTH>(rankBB(7)), 0ULL);
    EXPECT_EQ(shift<SOUTH>(rankBB(0)), 0ULL);
    EXPECT_EQ(shift<NORTH>(rankBB(1)), rankBB(2));
    EXPECT_EQ(shift<NORTH + NORTH>(rankBB(1)), rankBB(3));
}

// --- Leapers -----------------------------------------------------------------

TEST(KnightAttacks, CountsOnCornersEdgesAndCenter)
{
    EXPECT_EQ(std::popcount(KNIGHT_ATTACKS[A1]), 2);
    EXPECT_EQ(std::popcount(KNIGHT_ATTACKS[H8]), 2);
    EXPECT_EQ(std::popcount(KNIGHT_ATTACKS[B1]), 3);
    EXPECT_EQ(std::popcount(KNIGHT_ATTACKS[A4]), 4);
    EXPECT_EQ(std::popcount(KNIGHT_ATTACKS[E4]), 8);
    EXPECT_EQ(KNIGHT_ATTACKS[B1], squares({A3, C3, D2}));
    EXPECT_EQ(KNIGHT_ATTACKS[E4], squares({D6, F6, C5, G5, C3, G3, D2, F2}));
}

TEST(KnightAttacks, TotalOverTheBoard)
{
    int total = 0;

    for (Square sq = 0; sq < SQUARE_COUNT; ++sq)
        total += std::popcount(KNIGHT_ATTACKS[sq]);
    EXPECT_EQ(total, 336);
}

TEST(KingAttacks, CountsOnCornersEdgesAndCenter)
{
    EXPECT_EQ(std::popcount(KING_ATTACKS[A1]), 3);
    EXPECT_EQ(std::popcount(KING_ATTACKS[E1]), 5);
    EXPECT_EQ(std::popcount(KING_ATTACKS[E4]), 8);
    EXPECT_EQ(KING_ATTACKS[H8], squares({G8, G7, H7}));
}

TEST(KingAttacks, TotalOverTheBoard)
{
    int total = 0;

    for (Square sq = 0; sq < SQUARE_COUNT; ++sq)
        total += std::popcount(KING_ATTACKS[sq]);
    EXPECT_EQ(total, 420);
}

TEST(PawnAttacks, DirectionDependsOnColor)
{
    EXPECT_EQ(PAWN_ATTACKS[WHITE][E4], squares({D5, F5}));
    EXPECT_EQ(PAWN_ATTACKS[BLACK][E4], squares({D3, F3}));
    EXPECT_EQ(PAWN_ATTACKS[WHITE][A2], squares({B3})) << "no wrap on the a-file";
    EXPECT_EQ(PAWN_ATTACKS[WHITE][H2], squares({G3})) << "no wrap on the h-file";
    EXPECT_EQ(PAWN_ATTACKS[WHITE][E8], 0ULL);
    EXPECT_EQ(PAWN_ATTACKS[BLACK][E1], 0ULL);
}

TEST(LeaperAttacks, AreSymmetric)
{
    // if a knight/king on A attacks B, one on B attacks A; a white pawn on A hits B iff a black pawn on B hits A
    for (Square a = 0; a < SQUARE_COUNT; ++a) {
        for (Square b = 0; b < SQUARE_COUNT; ++b) {
            EXPECT_EQ(getBit(KNIGHT_ATTACKS[a], b), getBit(KNIGHT_ATTACKS[b], a));
            EXPECT_EQ(getBit(KING_ATTACKS[a], b), getBit(KING_ATTACKS[b], a));
            EXPECT_EQ(getBit(PAWN_ATTACKS[WHITE][a], b), getBit(PAWN_ATTACKS[BLACK][b], a));
        }
    }
}

TEST(LeaperAttacks, NeverAttackTheirOwnSquare)
{
    for (Square sq = 0; sq < SQUARE_COUNT; ++sq) {
        EXPECT_FALSE(getBit(KNIGHT_ATTACKS[sq], sq));
        EXPECT_FALSE(getBit(KING_ATTACKS[sq], sq));
    }
}

// --- Sliders -----------------------------------------------------------------

TEST(Rays, GoToTheEdgeOfTheBoard)
{
    EXPECT_EQ(RAY<NORTH>[A1], fileBB(0) & ~squareBB(A1));
    EXPECT_EQ(RAY<EAST>[A1], rankBB(0) & ~squareBB(A1));
    EXPECT_EQ(RAY<NORTH_EAST>[A1], squares({B2, C3, D4, E5, F6, G7, H8}));
    EXPECT_EQ(RAY<SOUTH>[A1], 0ULL);
}

TEST(SlidingAttacks, StopOnAndIncludeTheFirstBlocker)
{
    const bitboardType occupied = squares({E6, B4, E2});

    EXPECT_EQ(attacks<ROOK>(E4, occupied), squares({E5, E6, F4, G4, H4, D4, C4, B4, E3, E2}));
}

TEST(SlidingAttacks, EmptyBoardCounts)
{
    for (Square sq = 0; sq < SQUARE_COUNT; ++sq) {
        EXPECT_EQ(std::popcount(attacks<ROOK>(sq, 0)), 14) << "a rook always sees 14 squares";
        EXPECT_EQ(attacks<QUEEN>(sq, 0), attacks<ROOK>(sq, 0) | attacks<BISHOP>(sq, 0));
    }
    EXPECT_EQ(std::popcount(attacks<BISHOP>(A1, 0)), 7);
    EXPECT_EQ(std::popcount(attacks<BISHOP>(D4, 0)), 13);
    EXPECT_EQ(std::popcount(attacks<QUEEN>(D4, 0)), 27);
}

TEST(SlidingAttacks, LeapersIgnoreOccupancy)
{
    for (Square sq = 0; sq < SQUARE_COUNT; ++sq) {
        EXPECT_EQ(attacks<KNIGHT>(sq, ~0ULL), KNIGHT_ATTACKS[sq]);
        EXPECT_EQ(attacks<KING>(sq, ~0ULL), KING_ATTACKS[sq]);
    }
}

TEST(SlidingAttacks, MatchNaiveReferenceOnRandomOccupancies)
{
    std::mt19937_64 rng(42);

    for (int i = 0; i < 2000; ++i) {
        // sparse and dense boards: AND of random words gives ~25% occupancy, OR gives ~75%
        const bitboardType occupied = i % 2 == 0 ? rng() & rng() : rng() | rng();
        for (Square sq = 0; sq < SQUARE_COUNT; ++sq) {
            ASSERT_EQ(attacks<ROOK>(sq, occupied), testutils::naiveSlidingAttacks(sq, occupied, false)) << "rook on " << bitToSquare(sq);
            ASSERT_EQ(attacks<BISHOP>(sq, occupied), testutils::naiveSlidingAttacks(sq, occupied, true)) << "bishop on " << bitToSquare(sq);
        }
    }
}

TEST(SlidingAttacks, AreSymmetricForAGivenOccupancy)
{
    std::mt19937_64 rng(7);

    for (int i = 0; i < 50; ++i) {
        const bitboardType occupied = rng() & rng();
        for (Square a = 0; a < SQUARE_COUNT; ++a)
            for (Square b = 0; b < SQUARE_COUNT; ++b)
                ASSERT_EQ(getBit(attacks<QUEEN>(a, occupied), b), getBit(attacks<QUEEN>(b, occupied), a));
    }
}

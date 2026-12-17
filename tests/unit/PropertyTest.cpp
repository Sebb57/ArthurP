/**
 * @file PropertyTest.cpp
 * @brief invariants checked on thousands of positions from random games (whole move pipeline)
 *
 * @author Seb
 * @date 2026-12-11
**/

#include "TestUtils.hpp"
#include "engine/Bitboard.hpp"
#include "engine/Types.hpp"
#include "engine/moveGeneration/MoveGenerator.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <bit>
#include <cstdlib>
#include <string>
#include <vector>

using namespace engine;
using testutils::toFen;

namespace {

constexpr int GAMES = 300;
constexpr int MAX_PLIES = 200;

std::string mirrorMove(const std::string& move)
{
    std::string mirrored = move;

    mirrored[1] = static_cast<char>('1' + ('8' - move[1]));
    mirrored[3] = static_cast<char>('1' + ('8' - move[3]));
    return mirrored;
}

} // namespace

TEST(Property, LegalMovesNeverLeaveTheKingInCheck)
{
    testutils::forEachRandomGamePosition(GAMES, 61, MAX_PLIES, [](const Bitboard& before, const Move& move, const Bitboard& after) {
        ASSERT_FALSE(movegen::isInCheck(after, before.getSideToMove())) << moveToText(move) << " in " << toFen(before);
    });
}

TEST(Property, EveryMoveFlipsTheSideToMove)
{
    testutils::forEachRandomGamePosition(GAMES, 62, MAX_PLIES, [](const Bitboard& before, const Move&, const Bitboard& after) {
        ASSERT_EQ(after.getSideToMove(), ~before.getSideToMove());
    });
}

TEST(Property, MaterialChangesOnlyThroughCapturesAndPromotions)
{
    testutils::forEachRandomGamePosition(GAMES, 63, MAX_PLIES, [](const Bitboard& before, const Move& move, const Bitboard& after) {
        const Color us = before.getSideToMove();
        const int ownBefore = std::popcount(before.getColorPieces(us));
        const int theirsBefore = std::popcount(before.getColorPieces(~us));

        ASSERT_EQ(std::popcount(after.getColorPieces(us)), ownBefore) << "a move never removes our own pieces";
        ASSERT_EQ(std::popcount(after.getColorPieces(~us)), theirsBefore - (move.capture ? 1 : 0)) << moveToText(move);
        const int pawnsLost = std::popcount(before.getPieceBitboard(us, PAWN)) - std::popcount(after.getPieceBitboard(us, PAWN));
        ASSERT_EQ(pawnsLost, move.promotion ? 1 : 0) << moveToText(move);
    });
}

TEST(Property, EnPassantSquareOnlyAfterADoublePush)
{
    testutils::forEachRandomGamePosition(GAMES, 64, MAX_PLIES, [](const Bitboard& before, const Move& move, const Bitboard& after) {
        const bool doublePush = pieceType(before.getPieceAt(move.from)) == PAWN && std::abs(move.to - move.from) == 16;
        ASSERT_EQ(after.getEnPassantSquare() != NO_SQUARE, doublePush) << moveToText(move);
        if (doublePush) {
            ASSERT_EQ(after.getEnPassantSquare(), (move.from + move.to) / 2);
        }
    });
}

TEST(Property, CastlingRightsNeverComeBack)
{
    testutils::forEachRandomGamePosition(GAMES, 65, MAX_PLIES, [](const Bitboard& before, const Move&, const Bitboard& after) {
        ASSERT_EQ(after.getCastlingRights() & ~before.getCastlingRights(), NO_CASTLING);
    });
}

TEST(Property, KingsAreNeverCapturedAndNeverAdjacent)
{
    testutils::forEachRandomGamePosition(GAMES, 66, MAX_PLIES, [](const Bitboard&, const Move& move, const Bitboard& after) {
        ASSERT_EQ(std::popcount(after.getPieceBitboard(WHITE, KING)), 1) << moveToText(move);
        ASSERT_EQ(std::popcount(after.getPieceBitboard(BLACK, KING)), 1) << moveToText(move);
        const Square whiteKing = std::countr_zero(after.getPieceBitboard(WHITE, KING));
        const Square blackKing = std::countr_zero(after.getPieceBitboard(BLACK, KING));
        ASSERT_GT(std::max(std::abs(fileOf(whiteKing) - fileOf(blackKing)), std::abs(rankOf(whiteKing) - rankOf(blackKing))), 1) << toFen(after);
    });
}

TEST(Property, MirroredPositionHasMirroredMoves)
{
    // color symmetry of the whole generator: same moves, ranks flipped
    for (const Bitboard& board : testutils::randomPositions(500, 67, 120)) {
        std::vector<std::string> expected;
        for (const std::string& move : testutils::legalMoveTexts(board))
            expected.push_back(mirrorMove(move));
        std::ranges::sort(expected);

        const Bitboard mirrored = testutils::fromFen(testutils::mirrorFen(toFen(board)));
        ASSERT_EQ(testutils::legalMoveTexts(mirrored), expected) << toFen(board);
    }
}

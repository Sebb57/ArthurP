/**
 * @file TypesTest.cpp
 * @brief squares, bitboards, pieces, castling descriptors and move text (engine/Types.hpp)
 *
 * @author Seb
 * @date 2026-12-11
**/

#include "engine/Types.hpp"
#include <gtest/gtest.h>
#include <bit>
#include <set>
#include <string>
#include <vector>

using namespace engine;

// Everything in Types.hpp is constexpr: these checks run at compile time.
static_assert(squareToBit("a1") == A1);
static_assert(squareToBit("h8") == H8);
static_assert(makeSquare(4, 3) == E4);
static_assert(fileOf(E4) == 4 && rankOf(E4) == 3);
static_assert(makePiece(BLACK, KNIGHT) == BN);
static_assert(~WHITE == BLACK && ~BLACK == WHITE);

// --- Squares -----------------------------------------------------------------

TEST(Squares, FileRankRoundTripForEverySquare)
{
    for (Square sq = 0; sq < SQUARE_COUNT; ++sq) {
        EXPECT_EQ(makeSquare(fileOf(sq), rankOf(sq)), sq);
        EXPECT_GE(fileOf(sq), 0);
        EXPECT_LT(fileOf(sq), 8);
        EXPECT_GE(rankOf(sq), 0);
        EXPECT_LT(rankOf(sq), 8);
    }
}

TEST(Squares, LayoutIsLittleEndianRankFile)
{
    EXPECT_EQ(A1, 0);
    EXPECT_EQ(H1, 7);
    EXPECT_EQ(A2, 8);
    EXPECT_EQ(A8, 56);
    EXPECT_EQ(H8, 63);
    EXPECT_EQ(E4, 28);
}

TEST(Squares, IsOnBoardBoundaries)
{
    EXPECT_TRUE(isOnBoard(0, 0));
    EXPECT_TRUE(isOnBoard(7, 7));
    EXPECT_FALSE(isOnBoard(-1, 0));
    EXPECT_FALSE(isOnBoard(0, -1));
    EXPECT_FALSE(isOnBoard(8, 0));
    EXPECT_FALSE(isOnBoard(0, 8));
}

TEST(Squares, AlgebraicNotationRoundTripForEverySquare)
{
    for (Square sq = 0; sq < SQUARE_COUNT; ++sq)
        EXPECT_EQ(squareToBit(bitToSquare(sq)), sq) << bitToSquare(sq);
    EXPECT_EQ(bitToSquare(E4), "e4");
    EXPECT_EQ(bitToSquare(A1), "a1");
    EXPECT_EQ(bitToSquare(H8), "h8");
    EXPECT_EQ(squareToBit("d5"), D5);
}

// --- Bitboards ---------------------------------------------------------------

TEST(Bitboards, SquareBitboardHasExactlyOneBit)
{
    for (Square sq = 0; sq < SQUARE_COUNT; ++sq) {
        EXPECT_EQ(std::popcount(squareBB(sq)), 1);
        EXPECT_EQ(std::countr_zero(squareBB(sq)), sq);
    }
}

TEST(Bitboards, FilesAndRanksHaveEightSquares)
{
    for (int i = 0; i < 8; ++i) {
        EXPECT_EQ(std::popcount(fileBB(i)), 8);
        EXPECT_EQ(std::popcount(rankBB(i)), 8);
        for (int j = 0; j < 8; ++j) {
            EXPECT_TRUE(getBit(fileBB(i), makeSquare(i, j)));
            EXPECT_TRUE(getBit(rankBB(i), makeSquare(j, i)));
        }
    }
    EXPECT_EQ(fileBB(0) & fileBB(1), 0ULL);
    EXPECT_EQ(rankBB(0) | rankBB(1) | rankBB(2) | rankBB(3) | rankBB(4) | rankBB(5) | rankBB(6) | rankBB(7), ~0ULL);
}

TEST(Bitboards, SetClearGetBit)
{
    bitboardType bb = 0;

    setBit(bb, E4);
    EXPECT_TRUE(getBit(bb, E4));
    EXPECT_EQ(bb, squareBB(E4));
    setBit(bb, E4);
    EXPECT_EQ(std::popcount(bb), 1) << "setting twice is idempotent";
    clearBit(bb, E4);
    EXPECT_FALSE(getBit(bb, E4));
    EXPECT_EQ(bb, 0ULL);
    clearBit(bb, A1);
    EXPECT_EQ(bb, 0ULL) << "clearing an empty bit is a no-op";
}

TEST(Bitboards, SquareRangeIsInclusiveAndSymmetric)
{
    EXPECT_EQ(squareRange(E1, H1), squareBB(E1) | squareBB(F1) | squareBB(G1) | squareBB(H1));
    EXPECT_EQ(squareRange(H1, E1), squareRange(E1, H1));
    EXPECT_EQ(squareRange(C3, C3), squareBB(C3));
    EXPECT_EQ(std::popcount(squareRange(A1, H8)), 64);
}

TEST(Bitboards, SquaresOfIteratesSetBitsInAscendingOrder)
{
    const bitboardType bb = squareBB(H8) | squareBB(A1) | squareBB(E4) | squareBB(D5);
    std::vector<Square> visited;

    for (const Square sq : squaresOf(bb))
        visited.push_back(sq);
    EXPECT_EQ(visited, (std::vector<Square>{A1, E4, D5, H8}));
}

TEST(Bitboards, SquaresOfEmptyAndFullBoards)
{
    int count = 0;

    for ([[maybe_unused]] const Square sq : squaresOf(0))
        ++count;
    EXPECT_EQ(count, 0);
    for ([[maybe_unused]] const Square sq : squaresOf(~0ULL))
        ++count;
    EXPECT_EQ(count, 64);
}

TEST(Bitboards, SquareIteratorPostIncrementReturnsPreviousValue)
{
    SquareIterator it{squareBB(B2) | squareBB(C3)};
    const SquareIterator before = it++;

    EXPECT_EQ(*before, B2);
    EXPECT_EQ(*it, C3);
    ++it;
    EXPECT_EQ(it, SquareRange::end());
}

// --- Colors and pieces -------------------------------------------------------

TEST(Pieces, MakePieceRoundTrip)
{
    for (const Color color : {WHITE, BLACK}) {
        for (int t = PAWN; t <= KING; ++t) {
            const auto type = static_cast<PieceType>(t);
            const Piece piece = makePiece(color, type);
            EXPECT_NE(piece, EMPTY);
            EXPECT_EQ(pieceColor(piece), color);
            EXPECT_EQ(pieceType(piece), type);
        }
    }
}

TEST(Pieces, EveryPieceIsDistinct)
{
    std::set<Piece> pieces;

    for (const Color color : {WHITE, BLACK})
        for (int t = PAWN; t <= KING; ++t)
            pieces.insert(makePiece(color, static_cast<PieceType>(t)));
    EXPECT_EQ(pieces.size(), 12U);
}

TEST(Pieces, ValuesInCentipawns)
{
    EXPECT_EQ(pieceValue(WP), 100);
    EXPECT_EQ(pieceValue(WN), 320);
    EXPECT_EQ(pieceValue(WB), 330);
    EXPECT_EQ(pieceValue(WR), 500);
    EXPECT_EQ(pieceValue(WQ), 900);
    EXPECT_EQ(pieceValue(WK), 0);
    EXPECT_EQ(pieceValue(EMPTY), 0);
}

TEST(Pieces, ValuesDoNotDependOnColor)
{
    for (int t = PAWN; t <= KING; ++t) {
        const auto type = static_cast<PieceType>(t);
        EXPECT_EQ(pieceValue(makePiece(WHITE, type)), pieceValue(makePiece(BLACK, type)));
    }
}

TEST(Pieces, ValuesAreOrdered)
{
    EXPECT_LT(pieceValue(WP), pieceValue(WN));
    EXPECT_LE(pieceValue(WN), pieceValue(WB));
    EXPECT_LT(pieceValue(WB), pieceValue(WR));
    EXPECT_LT(pieceValue(WR), pieceValue(WQ));
}

// --- Castling ----------------------------------------------------------------

TEST(Castling, DescriptorsMatchTheRules)
{
    const Castling& whiteShort = CASTLINGS[WHITE][0];
    const Castling& whiteLong = CASTLINGS[WHITE][1];
    const Castling& blackShort = CASTLINGS[BLACK][0];
    const Castling& blackLong = CASTLINGS[BLACK][1];

    EXPECT_EQ(whiteShort.right, WHITE_KINGSIDE);
    EXPECT_EQ(whiteShort.kingTo, G1);
    EXPECT_EQ(whiteShort.rookFrom, H1);
    EXPECT_EQ(whiteShort.rookTo, F1);
    EXPECT_EQ(whiteLong.right, WHITE_QUEENSIDE);
    EXPECT_EQ(whiteLong.kingTo, C1);
    EXPECT_EQ(whiteLong.rookFrom, A1);
    EXPECT_EQ(whiteLong.rookTo, D1);
    EXPECT_EQ(blackShort.kingFrom, E8);
    EXPECT_EQ(blackShort.kingTo, G8);
    EXPECT_EQ(blackLong.kingTo, C8);
    EXPECT_EQ(blackLong.rookTo, D8);
}

TEST(Castling, MustBeEmptySquares)
{
    EXPECT_EQ(CASTLINGS[WHITE][0].mustBeEmpty(), squareBB(F1) | squareBB(G1));
    EXPECT_EQ(CASTLINGS[WHITE][1].mustBeEmpty(), squareBB(B1) | squareBB(C1) | squareBB(D1));
    EXPECT_EQ(CASTLINGS[BLACK][0].mustBeEmpty(), squareBB(F8) | squareBB(G8));
    EXPECT_EQ(CASTLINGS[BLACK][1].mustBeEmpty(), squareBB(B8) | squareBB(C8) | squareBB(D8));
}

TEST(Castling, RightsAreDistinctBits)
{
    EXPECT_EQ(std::popcount(WHITE_KINGSIDE | WHITE_QUEENSIDE | BLACK_KINGSIDE | BLACK_QUEENSIDE), 4);
}

TEST(Castling, RightsLostBySquare)
{
    EXPECT_EQ(castlingRightsLost(E1), WHITE_KINGSIDE | WHITE_QUEENSIDE);
    EXPECT_EQ(castlingRightsLost(H1), WHITE_KINGSIDE);
    EXPECT_EQ(castlingRightsLost(A1), WHITE_QUEENSIDE);
    EXPECT_EQ(castlingRightsLost(E8), BLACK_KINGSIDE | BLACK_QUEENSIDE);
    EXPECT_EQ(castlingRightsLost(H8), BLACK_KINGSIDE);
    EXPECT_EQ(castlingRightsLost(A8), BLACK_QUEENSIDE);
}

TEST(Castling, OtherSquaresLoseNothing)
{
    for (Square sq = 0; sq < SQUARE_COUNT; ++sq) {
        if (sq == A1 || sq == E1 || sq == H1 || sq == A8 || sq == E8 || sq == H8)
            continue;
        EXPECT_EQ(castlingRightsLost(sq), NO_CASTLING) << bitToSquare(sq);
    }
}

// --- Moves -------------------------------------------------------------------

TEST(Moves, TextOfQuietMove)
{
    EXPECT_EQ(moveToText(Move{.from = E2, .to = E4}), "e2e4");
    EXPECT_EQ(moveToText(Move{.from = G1, .to = F3}), "g1f3");
}

TEST(Moves, TextOfPromotionsUsesLowercaseLetter)
{
    EXPECT_EQ(moveToText(Move{.from = E7, .to = E8, .promotionPiece = QUEEN, .promotion = true}), "e7e8q");
    EXPECT_EQ(moveToText(Move{.from = E7, .to = E8, .promotionPiece = ROOK, .promotion = true}), "e7e8r");
    EXPECT_EQ(moveToText(Move{.from = E7, .to = E8, .promotionPiece = BISHOP, .promotion = true}), "e7e8b");
    EXPECT_EQ(moveToText(Move{.from = B2, .to = A1, .promotionPiece = KNIGHT, .promotion = true, .capture = true}), "b2a1n");
}

TEST(Moves, PromotionPieceIgnoredWhenNotAPromotion)
{
    EXPECT_EQ(moveToText(Move{.from = E2, .to = E4, .promotionPiece = KNIGHT, .promotion = false}), "e2e4");
}

TEST(Moves, CastlingIsWrittenAsKingMove)
{
    EXPECT_EQ(moveToText(Move{.from = E1, .to = G1, .castle = true}), "e1g1");
    EXPECT_EQ(moveToText(Move{.from = E8, .to = C8, .castle = true}), "e8c8");
}

TEST(Moves, EqualityComparesEveryField)
{
    const Move base{.from = E5, .to = D6};

    EXPECT_EQ(base, (Move{.from = E5, .to = D6}));
    EXPECT_NE(base, (Move{.from = E5, .to = D6, .capture = true}));
    EXPECT_NE(base, (Move{.from = E5, .to = D6, .enPassant = true}));
    EXPECT_NE(base, (Move{.from = E5, .to = D5}));
}

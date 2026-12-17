/**
 * @file BitboardTest.cpp
 * @brief position representation: FEN loading, makeMove and internal consistency (engine/Bitboard.hpp)
 *
 * @author Seb
 * @date 2026-12-11
**/

#include "TestUtils.hpp"
#include "engine/Bitboard.hpp"
#include "engine/Types.hpp"
#include <gtest/gtest.h>
#include <bit>
#include <string>

using namespace engine;
using testutils::fenPrefix;
using testutils::fromFen;
using testutils::playMoves;
using testutils::toFen;

// --- Construction and FEN loading --------------------------------------------

TEST(BitboardFen, DefaultConstructorIsTheStartPosition)
{
    const Bitboard board;

    EXPECT_EQ(toFen(board), fenPrefix(testutils::STARTPOS));
    EXPECT_EQ(board.getSideToMove(), WHITE);
    EXPECT_EQ(board.getCastlingRights(), WHITE_KINGSIDE | WHITE_QUEENSIDE | BLACK_KINGSIDE | BLACK_QUEENSIDE);
    EXPECT_EQ(board.getEnPassantSquare(), NO_SQUARE);
    EXPECT_EQ(std::popcount(board.getOccupied()), 32);
    EXPECT_EQ(std::popcount(board.getColorPieces(WHITE)), 16);
    EXPECT_EQ(std::popcount(board.getColorPieces(BLACK)), 16);
    EXPECT_TRUE(board.isConsistent());
}

TEST(BitboardFen, StartPositionPieces)
{
    const Bitboard board;

    EXPECT_EQ(board.getPieceAt(E1), WK);
    EXPECT_EQ(board.getPieceAt(D1), WQ);
    EXPECT_EQ(board.getPieceAt(A8), BR);
    EXPECT_EQ(board.getPieceAt(G8), BN);
    EXPECT_EQ(board.getPieceAt(E4), EMPTY);
    EXPECT_EQ(board.getPieceBitboard(WHITE, PAWN), rankBB(1));
    EXPECT_EQ(board.getPieceBitboard(BP), rankBB(6));
    EXPECT_EQ(board.getPieceBitboard(BLACK, KING), squareBB(E8));
    EXPECT_EQ(board.getEmpty(), rankBB(2) | rankBB(3) | rankBB(4) | rankBB(5));
}

TEST(BitboardFen, RoundTripOfReferencePositions)
{
    for (const std::string_view fen : testutils::referencePositions()) {
        const Bitboard board = fromFen(fen);
        EXPECT_EQ(toFen(board), fenPrefix(fen));
        EXPECT_TRUE(board.isConsistent()) << fen;
    }
}

TEST(BitboardFen, SideToMove)
{
    EXPECT_EQ(fromFen("4k3/8/8/8/8/8/8/4K3 w - - 0 1").getSideToMove(), WHITE);
    EXPECT_EQ(fromFen("4k3/8/8/8/8/8/8/4K3 b - - 0 1").getSideToMove(), BLACK);
}

TEST(BitboardFen, CastlingRightsSubset)
{
    EXPECT_EQ(fromFen("r3k2r/8/8/8/8/8/8/R3K2R w Kq - 0 1").getCastlingRights(), WHITE_KINGSIDE | BLACK_QUEENSIDE);
    EXPECT_EQ(fromFen("r3k2r/8/8/8/8/8/8/R3K2R w - - 0 1").getCastlingRights(), NO_CASTLING);
}

TEST(BitboardFen, CastlingRightsWithoutRookOrKingAreDropped)
{
    // the FEN claims every right, but the h1 rook and the black king are not home
    const Bitboard board = fromFen("r6r/4k3/8/8/8/8/8/R3K3 w KQkq - 0 1");

    EXPECT_EQ(board.getCastlingRights(), WHITE_QUEENSIDE);
    EXPECT_TRUE(board.isConsistent());
}

TEST(BitboardFen, EnPassantSquare)
{
    EXPECT_EQ(fromFen("rnbqkbnr/pppp1ppp/8/8/3Pp3/8/PPP1PPPP/RNBQKBNR b KQkq d3 0 2").getEnPassantSquare(), D3);
    EXPECT_EQ(fromFen(testutils::STARTPOS).getEnPassantSquare(), NO_SQUARE);
}

TEST(BitboardFen, MalformedEnPassantIsIgnored)
{
    EXPECT_EQ(fromFen("4k3/8/8/8/8/8/8/4K3 w - z9 0 1").getEnPassantSquare(), NO_SQUARE);
    EXPECT_EQ(fromFen("4k3/8/8/8/8/8/8/4K3 w - e 0 1").getEnPassantSquare(), NO_SQUARE);
}

TEST(BitboardFen, OnlyPlacementGivesDefaults)
{
    const Bitboard board = fromFen("4k3/8/8/8/8/8/8/4K3");

    EXPECT_EQ(board.getSideToMove(), WHITE);
    EXPECT_EQ(board.getCastlingRights(), NO_CASTLING);
    EXPECT_EQ(board.getEnPassantSquare(), NO_SQUARE);
    EXPECT_EQ(board.getPieceAt(E8), BK);
}

TEST(BitboardFen, LoadingReplacesThePreviousPosition)
{
    Bitboard board;

    board.loadFEN("4k3/8/8/8/8/8/8/4K3 b - - 0 1");
    EXPECT_EQ(std::popcount(board.getOccupied()), 2);
    EXPECT_EQ(board.getCastlingRights(), NO_CASTLING);
    EXPECT_EQ(board.getPieceAt(A1), EMPTY);
    EXPECT_TRUE(board.isConsistent());
}

TEST(BitboardFen, UnknownCharactersAndOverflowingRanksDoNotCorruptTheBoard)
{
    // 'x' is skipped as one square; extra squares past the h-file are dropped
    const Bitboard board = fromFen("4k3/8/8/3x4/8/8/8/4K3PPPP w - - 0 1");

    EXPECT_TRUE(board.isConsistent());
    EXPECT_EQ(board.getPieceAt(E1), WK);
    EXPECT_EQ(board.getPieceAt(D5), EMPTY);
    EXPECT_EQ(std::popcount(board.getOccupied()), 2);
}

TEST(BitboardFen, EmptyStringGivesAnEmptyBoard)
{
    const Bitboard board = fromFen("");

    EXPECT_EQ(board.getOccupied(), 0ULL);
    EXPECT_TRUE(board.isConsistent());
}

// --- makeMove ----------------------------------------------------------------

TEST(BitboardMakeMove, QuietMoveFlipsSideAndMovesPiece)
{
    Bitboard board;

    playMoves(board, {"g1f3"});
    EXPECT_EQ(board.getPieceAt(G1), EMPTY);
    EXPECT_EQ(board.getPieceAt(F3), WN);
    EXPECT_EQ(board.getSideToMove(), BLACK);
    EXPECT_EQ(board.getEnPassantSquare(), NO_SQUARE);
    EXPECT_TRUE(board.isConsistent());
}

TEST(BitboardMakeMove, DoublePushSetsTheEnPassantSquare)
{
    Bitboard board;

    playMoves(board, {"e2e4"});
    EXPECT_EQ(board.getEnPassantSquare(), E3);
    playMoves(board, {"d7d5"});
    EXPECT_EQ(board.getEnPassantSquare(), D6);
    playMoves(board, {"g1f3"});
    EXPECT_EQ(board.getEnPassantSquare(), NO_SQUARE) << "the en passant square only lasts one ply";
}

TEST(BitboardMakeMove, CaptureRemovesTheCapturedPiece)
{
    Bitboard board;

    playMoves(board, {"e2e4", "d7d5", "e4d5"});
    EXPECT_EQ(board.getPieceAt(D5), WP);
    EXPECT_EQ(board.getPieceAt(E4), EMPTY);
    EXPECT_EQ(std::popcount(board.getPieceBitboard(BLACK, PAWN)), 7);
    EXPECT_EQ(std::popcount(board.getOccupied()), 31);
    EXPECT_TRUE(board.isConsistent());
}

TEST(BitboardMakeMove, EnPassantRemovesThePawnBehind)
{
    Bitboard board = fromFen("rnbqkbnr/ppp1p1pp/8/3pPp2/8/8/PPPP1PPP/RNBQKBNR w KQkq f6 0 3");

    playMoves(board, {"e5f6"});
    EXPECT_EQ(board.getPieceAt(F6), WP);
    EXPECT_EQ(board.getPieceAt(F5), EMPTY) << "the captured pawn is behind the target square";
    EXPECT_EQ(board.getPieceAt(E5), EMPTY);
    EXPECT_EQ(board.getPieceAt(D5), BP) << "the other pawn is untouched";
    EXPECT_TRUE(board.isConsistent());
}

TEST(BitboardMakeMove, BlackEnPassant)
{
    Bitboard board = fromFen("4k3/8/8/8/3pP3/8/8/4K3 b - e3 0 1");

    playMoves(board, {"d4e3"});
    EXPECT_EQ(board.getPieceAt(E3), BP);
    EXPECT_EQ(board.getPieceAt(E4), EMPTY);
    EXPECT_EQ(board.getPieceBitboard(WHITE, PAWN), 0ULL);
}

TEST(BitboardMakeMove, PromotionReplacesThePawn)
{
    for (const auto& [text, piece] : {std::pair{"a7a8q", WQ}, std::pair{"a7a8r", WR}, std::pair{"a7a8b", WB}, std::pair{"a7a8n", WN}}) {
        Bitboard board = fromFen("4k3/P7/8/8/8/8/8/4K3 w - - 0 1");
        playMoves(board, {text});
        EXPECT_EQ(board.getPieceAt(A8), piece) << text;
        EXPECT_EQ(board.getPieceBitboard(WHITE, PAWN), 0ULL) << text;
        EXPECT_TRUE(board.isConsistent()) << text;
    }
}

TEST(BitboardMakeMove, CapturePromotionByBlack)
{
    Bitboard board = fromFen("4k3/8/8/8/8/8/6p1/4K2R b K - 0 1");

    playMoves(board, {"g2h1n"});
    EXPECT_EQ(board.getPieceAt(H1), BN);
    EXPECT_EQ(board.getPieceBitboard(WHITE, ROOK), 0ULL);
    EXPECT_EQ(board.getCastlingRights(), NO_CASTLING) << "capturing the h1 rook removes the right";
    EXPECT_TRUE(board.isConsistent());
}

TEST(BitboardMakeMove, CastlingMovesKingAndRook)
{
    struct Case {
        std::string_view fen;
        std::string_view move;
        std::string_view expected;
    };
    const Case cases[] = {
        {"r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1", "e1g1", "r3k2r/8/8/8/8/8/8/R4RK1 b kq -"},
        {"r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1", "e1c1", "r3k2r/8/8/8/8/8/8/2KR3R b kq -"},
        {"r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 0 1", "e8g8", "r4rk1/8/8/8/8/8/8/R3K2R w KQ -"},
        {"r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 0 1", "e8c8", "2kr3r/8/8/8/8/8/8/R3K2R w KQ -"},
    };

    for (const Case& c : cases) {
        Bitboard board = fromFen(c.fen);
        playMoves(board, {c.move});
        EXPECT_EQ(toFen(board), c.expected) << c.move;
        EXPECT_TRUE(board.isConsistent()) << c.move;
    }
}

TEST(BitboardMakeMove, KingMoveLosesBothRights)
{
    Bitboard board = fromFen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");

    playMoves(board, {"e1e2"});
    EXPECT_EQ(board.getCastlingRights(), BLACK_KINGSIDE | BLACK_QUEENSIDE);
}

TEST(BitboardMakeMove, RookMoveLosesOneRight)
{
    Bitboard board = fromFen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");

    playMoves(board, {"a1a2"});
    EXPECT_EQ(board.getCastlingRights(), WHITE_KINGSIDE | BLACK_KINGSIDE | BLACK_QUEENSIDE);
    playMoves(board, {"h8h7"});
    EXPECT_EQ(board.getCastlingRights(), WHITE_KINGSIDE | BLACK_QUEENSIDE);
}

TEST(BitboardMakeMove, CapturingARookRemovesTheOpponentRight)
{
    Bitboard board = fromFen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");

    playMoves(board, {"a1a8"});
    EXPECT_EQ(board.getCastlingRights(), WHITE_KINGSIDE | BLACK_KINGSIDE);
    EXPECT_TRUE(board.isConsistent());
}

TEST(BitboardMakeMove, MoveFromAnEmptySquareIsIgnored)
{
    Bitboard board;
    const std::string before = toFen(board);

    board.makeMove(Move{.from = E4, .to = E5});
    EXPECT_EQ(toFen(board), before);
}

TEST(BitboardMakeMove, CopyMakeLeavesTheOriginalUntouched)
{
    // the search relies on copy-make: playing on a copy must never alter the source
    const Bitboard original = fromFen(testutils::KIWIPETE);
    Bitboard copy = original;

    playMoves(copy, {"e1g1", "h3g2", "e5f7"});
    EXPECT_EQ(toFen(original), fenPrefix(testutils::KIWIPETE));
    EXPECT_NE(toFen(copy), toFen(original));
}

TEST(BitboardMakeMove, FullGameKeepsTheBoardConsistent)
{
    // the Opera game, Morphy 1858, in UCI notation
    Bitboard board;

    playMoves(board, {"e2e4", "e7e5", "g1f3", "d7d6", "d2d4", "c8g4", "d4e5", "g4f3", "d1f3", "d6e5",
                      "f1c4", "g8f6", "f3b3", "d8e7", "b1c3", "c7c6", "c1g5", "b7b5", "c3b5", "c6b5",
                      "c4b5", "b8d7", "e1c1", "a8d8", "d1d7", "d8d7", "h1d1", "e7e6", "b5d7", "f6d7",
                      "b3b8", "d7b8", "d1d8"});
    EXPECT_TRUE(board.isConsistent());
    EXPECT_EQ(toFen(board), "1n1Rkb1r/p4ppp/4q3/4p1B1/4P3/8/PPP2PPP/2K5 b k -");
}

// --- Consistency check -------------------------------------------------------

TEST(BitboardConsistency, HoldsOnEveryRandomGamePosition)
{
    int checked = 0;

    testutils::forEachRandomGamePosition(200, 1234, 150, [&checked](const Bitboard&, const Move& move, const Bitboard& after) {
        ASSERT_TRUE(after.isConsistent()) << "after " << moveToText(move) << ": " << toFen(after);
        ++checked;
    });
    EXPECT_GT(checked, 10000);
}

TEST(BitboardDebug, PrintBoardShowsThePositionAndEveryPieceBitboard)
{
    const testutils::CoutCapture out;

    fromFen("4k3/8/8/8/8/8/4P3/4K3 w - - 0 1").printBoard();
    const std::string text = out.str();
    EXPECT_NE(text.find("=== Board ==="), std::string::npos);
    EXPECT_NE(text.find("8 . . . . k . . . "), std::string::npos) << text;
    EXPECT_NE(text.find("2 . . . . P . . . "), std::string::npos) << text;
    EXPECT_NE(text.find("WP:"), std::string::npos);
    EXPECT_NE(text.find("BK:"), std::string::npos);
}

/**
 * @file MoveGeneratorTest.cpp
 * @brief legal move generation, attacks and check detection (engine/moveGeneration/MoveGenerator.hpp)
 *
 * @author Seb
 * @date 2026-12-11
**/

#include "TestUtils.hpp"
#include "engine/Bitboard.hpp"
#include "engine/Types.hpp"
#include "engine/moveGeneration/Attacks.hpp"
#include "engine/moveGeneration/GenFlags.hpp"
#include "engine/moveGeneration/MoveGenerator.hpp"
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <algorithm>
#include <set>
#include <string>
#include <vector>

using namespace engine;
using engine::movegen::generateMoves;
using engine::movegen::GenFlags;
using engine::movegen::isInCheck;
using engine::movegen::isSquareAttacked;
using testutils::fromFen;
using testutils::legalMoveTexts;
using ::testing::Contains;
using ::testing::ElementsAre;
using ::testing::IsEmpty;
using ::testing::Not;
using ::testing::UnorderedElementsAre;

namespace {

constexpr GenFlags LEGAL{.legal = true, .illegal = false};
constexpr GenFlags ILLEGAL{.legal = false, .illegal = true};
constexpr GenFlags ALL{.legal = true, .illegal = true};

std::vector<std::string> movesFrom(const Bitboard& board, std::string_view from)
{
    std::vector<std::string> result;

    for (const std::string& move : legalMoveTexts(board))
        if (move.starts_with(from))
            result.push_back(move);
    return result;
}

} // namespace

// --- Move counts -------------------------------------------------------------

TEST(MoveGeneration, StartPositionHasTwentyMoves)
{
    EXPECT_THAT(legalMoveTexts(Bitboard{}),
                UnorderedElementsAre("a2a3", "a2a4", "b2b3", "b2b4", "c2c3", "c2c4", "d2d3", "d2d4", "e2e3", "e2e4",
                                     "f2f3", "f2f4", "g2g3", "g2g4", "h2h3", "h2h4", "b1a3", "b1c3", "g1f3", "g1h3"));
}

TEST(MoveGeneration, BlackAlsoHasTwentyMovesAfterE4)
{
    Bitboard board;

    testutils::playMoves(board, {"e2e4"});
    EXPECT_EQ(generateMoves(board).size(), 20U);
}

TEST(MoveGeneration, ReferencePositionCounts)
{
    EXPECT_EQ(generateMoves(fromFen(testutils::KIWIPETE)).size(), 48U);
    EXPECT_EQ(generateMoves(fromFen(testutils::POSITION_3)).size(), 14U);
    EXPECT_EQ(generateMoves(fromFen(testutils::POSITION_4)).size(), 6U);
    EXPECT_EQ(generateMoves(fromFen(testutils::POSITION_5)).size(), 44U);
    EXPECT_EQ(generateMoves(fromFen(testutils::POSITION_6)).size(), 46U);
}

TEST(MoveGeneration, NoDuplicateMoves)
{
    for (const Bitboard& board : testutils::randomPositions(300, 99)) {
        const std::vector<std::string> texts = testutils::moveTexts(generateMoves(board));
        const std::set<std::string> unique(texts.begin(), texts.end());
        ASSERT_EQ(unique.size(), texts.size()) << testutils::toFen(board);
    }
}

// --- Move flags --------------------------------------------------------------

TEST(MoveFlags, CaptureFlagMatchesTheTargetSquare)
{
    for (const Bitboard& board : testutils::randomPositions(300, 5)) {
        const Color them = ~board.getSideToMove();
        for (const Move& move : generateMoves<ALL>(board)) {
            const bool targetIsEnemy = getBit(board.getColorPieces(them), move.to);
            ASSERT_EQ(move.capture, targetIsEnemy || move.enPassant) << moveToText(move) << " in " << testutils::toFen(board);
        }
    }
}

TEST(MoveFlags, NeverCaptureOwnPieceOrKing)
{
    for (const Bitboard& board : testutils::randomPositions(300, 6)) {
        const Color us = board.getSideToMove();
        for (const Move& move : generateMoves(board)) {
            ASSERT_FALSE(getBit(board.getColorPieces(us), move.to)) << moveToText(move);
            ASSERT_NE(pieceType(board.getPieceAt(move.to)), KING) << moveToText(move) << " captures a king";
            ASSERT_EQ(pieceColor(board.getPieceAt(move.from)), us);
        }
    }
}

// --- Pawns -------------------------------------------------------------------

TEST(Pawns, PushesAndDoublePushes)
{
    EXPECT_THAT(movesFrom(Bitboard{}, "e2"), UnorderedElementsAre("e2e3", "e2e4"));
}

TEST(Pawns, BlockedPawnCannotPushNorDoublePush)
{
    // a knight on e3 blocks both the single and the double push
    EXPECT_THAT(movesFrom(fromFen("4k3/8/8/8/8/4n3/4P3/4K3 w - - 0 1"), "e2"), IsEmpty());
    // a piece on e4 still allows e3 but not e4
    EXPECT_THAT(movesFrom(fromFen("4k3/8/8/8/4n3/8/4P3/4K3 w - - 0 1"), "e2"), ElementsAre("e2e3"));
}

TEST(Pawns, CapturesDiagonallyOnly)
{
    EXPECT_THAT(movesFrom(fromFen("4k3/8/8/3p1p2/4P3/8/8/4K3 w - - 0 1"), "e4"), UnorderedElementsAre("e4d5", "e4e5", "e4f5"));
}

TEST(Pawns, NoCaptureWrapAroundTheBoardEdge)
{
    EXPECT_THAT(movesFrom(fromFen("4k3/8/8/p6p/P7/8/8/4K3 w - - 0 1"), "a4"), IsEmpty());
    EXPECT_THAT(movesFrom(fromFen("4k3/8/8/7p/P7/8/8/4K3 w - - 0 1"), "a4"), ElementsAre("a4a5"));
}

TEST(Pawns, PromotionGeneratesFourPieces)
{
    EXPECT_THAT(movesFrom(fromFen("4k3/1P6/8/8/8/8/8/4K3 w - - 0 1"), "b7"), UnorderedElementsAre("b7b8q", "b7b8r", "b7b8b", "b7b8n"));
}

TEST(Pawns, CapturePromotions)
{
    EXPECT_THAT(movesFrom(fromFen("n1n1k3/1P6/8/8/8/8/8/4K3 w - - 0 1"), "b7"),
                UnorderedElementsAre("b7b8q", "b7b8r", "b7b8b", "b7b8n", "b7a8q", "b7a8r", "b7a8b", "b7a8n", "b7c8q", "b7c8r", "b7c8b", "b7c8n"));
}

TEST(Pawns, BlackPromotes)
{
    EXPECT_THAT(movesFrom(fromFen("4k3/8/8/8/8/8/p7/4K3 b - - 0 1"), "a2"), UnorderedElementsAre("a2a1q", "a2a1r", "a2a1b", "a2a1n"));
}

TEST(EnPassant, IsGeneratedWhenAvailable)
{
    const Bitboard board = fromFen("rnbqkbnr/ppp1p1pp/8/3pPp2/8/8/PPPP1PPP/RNBQKBNR w KQkq f6 0 3");

    EXPECT_THAT(movesFrom(board, "e5"), UnorderedElementsAre("e5e6", "e5f6"));
    const std::vector<Move> moves = generateMoves(board);
    const auto ep = std::ranges::find_if(moves, [](const Move& m) { return moveToText(m) == "e5f6"; });
    ASSERT_NE(ep, moves.end());
    EXPECT_TRUE(ep->enPassant);
    EXPECT_TRUE(ep->capture);
}

TEST(EnPassant, OnlyForTheAdjacentPawns)
{
    // en passant square on f6 but the only white pawn is on b5
    EXPECT_THAT(movesFrom(fromFen("4k3/8/8/1P3p2/8/8/8/4K3 w - f6 0 1"), "b5"), ElementsAre("b5b6"));
}

TEST(EnPassant, IllegalWhenItExposesTheKingAlongTheRank)
{
    // capturing en passant removes both pawns from the 5th rank: the h5 rook would hit the king
    const Bitboard board = fromFen("8/8/8/K2pP2r/8/8/8/7k w - d6 0 1");

    EXPECT_THAT(legalMoveTexts(board), Not(Contains("e5d6")));
    EXPECT_THAT(testutils::sortedMoveTexts(generateMoves<ALL>(board)), Contains("e5d6")) << "pseudo-legal, filtered by legality";
}

TEST(EnPassant, CapturesTheCheckingPawn)
{
    // d2d4 gives check to the e5 king: taking it en passant is a legal evasion
    const Bitboard board = fromFen("8/8/8/4k3/2pP4/8/8/2K5 b - d3 0 1");

    EXPECT_TRUE(isInCheck(board, BLACK));
    EXPECT_THAT(legalMoveTexts(board), Contains("c4d3"));
}

// --- Pins, checks, mates -------------------------------------------------------

TEST(Pins, PinnedPieceCanOnlyMoveAlongThePin)
{
    // the e2 rook is pinned by the e8 rook: only e-file moves
    EXPECT_THAT(movesFrom(fromFen("4r1k1/8/8/8/8/8/4R3/4K3 w - - 0 1"), "e2"), UnorderedElementsAre("e2e3", "e2e4", "e2e5", "e2e6", "e2e7", "e2e8"));
}

TEST(Pins, PinnedKnightCannotMove)
{
    EXPECT_THAT(movesFrom(fromFen("4r1k1/8/8/8/8/8/4N3/4K3 w - - 0 1"), "e2"), IsEmpty());
}

TEST(Check, OnlyEvasionsAreLegal)
{
    // rook check on the e-file: king steps aside, the bishop blocks or the queen captures
    const Bitboard board = fromFen("4r1k1/8/8/8/8/2B5/3Q4/4K3 w - - 0 1");

    EXPECT_TRUE(isInCheck(board, WHITE));
    for (const std::string& move : legalMoveTexts(board)) {
        Bitboard next = board;
        testutils::playMoves(next, {move});
        EXPECT_FALSE(isInCheck(next, WHITE)) << move;
    }
    EXPECT_THAT(legalMoveTexts(board), UnorderedElementsAre("e1d1", "e1f1", "e1f2", "c3e5", "d2e2", "d2e3"));
}

TEST(Check, DoubleCheckAllowsOnlyKingMoves)
{
    // knight f3 and rook e8 both give check: capturing one checker is not enough
    const Bitboard board = fromFen("4r1k1/8/8/8/8/5n2/3B4/4K3 w - - 0 1");

    for (const std::string& move : legalMoveTexts(board))
        EXPECT_TRUE(move.starts_with("e1")) << move;
    EXPECT_FALSE(legalMoveTexts(board).empty());
}

TEST(Check, KingCannotCaptureADefendedPiece)
{
    // the d2 queen gives check and is defended by the c1 bishop: f1 is the only way out
    EXPECT_THAT(movesFrom(fromFen("4k3/8/8/8/8/8/3q4/2b1K3 w - - 0 1"), "e1"), ElementsAre("e1f1"));
}

TEST(Check, KingCannotStepAlongTheCheckingRay)
{
    // the rook checks along the 1st rank: f1 stays attacked "through" the king
    EXPECT_THAT(movesFrom(fromFen("6k1/8/8/8/8/8/8/r3K3 w - - 0 1"), "e1"), UnorderedElementsAre("e1d2", "e1e2", "e1f2"));
}

TEST(Mate, FoolsMateHasNoLegalMove)
{
    Bitboard board;

    testutils::playMoves(board, {"f2f3", "e7e5", "g2g4", "d8h4"});
    EXPECT_TRUE(isInCheck(board, WHITE));
    EXPECT_THAT(legalMoveTexts(board), IsEmpty());
}

TEST(Mate, StalemateHasNoLegalMoveAndNoCheck)
{
    const Bitboard board = fromFen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");

    EXPECT_FALSE(isInCheck(board, BLACK));
    EXPECT_THAT(legalMoveTexts(board), IsEmpty());
}

// --- Castling ----------------------------------------------------------------

TEST(CastlingGeneration, BothSidesWhenFreeAndSafe)
{
    EXPECT_THAT(legalMoveTexts(fromFen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1")), testing::IsSupersetOf({"e1g1", "e1c1"}));
    EXPECT_THAT(legalMoveTexts(fromFen("r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 0 1")), testing::IsSupersetOf({"e8g8", "e8c8"}));
}

TEST(CastlingGeneration, CastleMovesAreFlagged)
{
    for (const Move& move : generateMoves(fromFen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1")))
        EXPECT_EQ(move.castle, move.from == E1 && (move.to == G1 || move.to == C1)) << moveToText(move);
}

TEST(CastlingGeneration, NotWithoutTheRight)
{
    EXPECT_THAT(legalMoveTexts(fromFen("r3k2r/8/8/8/8/8/8/R3K2R w Qkq - 0 1")), Not(Contains("e1g1")));
    EXPECT_THAT(legalMoveTexts(fromFen("r3k2r/8/8/8/8/8/8/R3K2R w Kkq - 0 1")), Not(Contains("e1c1")));
}

TEST(CastlingGeneration, NotThroughPieces)
{
    EXPECT_THAT(legalMoveTexts(fromFen("4k3/8/8/8/8/8/8/R3KB1R w KQ - 0 1")), Not(Contains("e1g1")));
    EXPECT_THAT(legalMoveTexts(fromFen("4k3/8/8/8/8/8/8/RN2K2R w KQ - 0 1")), Not(Contains("e1c1"))) << "b1 must be empty too";
}

TEST(CastlingGeneration, NotOutOfCheck)
{
    EXPECT_THAT(legalMoveTexts(fromFen("4r1k1/8/8/8/8/8/8/R3K2R w KQ - 0 1")), Not(Contains("e1g1")));
}

TEST(CastlingGeneration, NotThroughAnAttackedSquare)
{
    // f1 is attacked by the f8 rook, d1 by the d8 rook
    EXPECT_THAT(legalMoveTexts(fromFen("3rkr2/8/8/8/8/8/8/R3K2R w KQ - 0 1")), Not(Contains("e1g1")));
    EXPECT_THAT(legalMoveTexts(fromFen("3rkr2/8/8/8/8/8/8/R3K2R w KQ - 0 1")), Not(Contains("e1c1")));
}

TEST(CastlingGeneration, NotIntoCheck)
{
    EXPECT_THAT(legalMoveTexts(fromFen("4k1r1/8/8/8/8/8/8/R3K2R w KQ - 0 1")), Not(Contains("e1g1")));
}

TEST(CastlingGeneration, QueensideAllowedWhenOnlyB1IsAttacked)
{
    // the king never crosses b1, only the rook does
    EXPECT_THAT(legalMoveTexts(fromFen("1r2k3/8/8/8/8/8/8/R3K3 w Q - 0 1")), Contains("e1c1"));
}

// --- GenFlags ----------------------------------------------------------------

TEST(GenFlagsSelection, DefaultIsLegalOnly)
{
    for (const Bitboard& board : testutils::randomPositions(50, 8))
        EXPECT_EQ(generateMoves(board), generateMoves<LEGAL>(board));
}

TEST(GenFlagsSelection, LegalAndIllegalPartitionThePseudoLegalMoves)
{
    for (const Bitboard& board : testutils::randomPositions(200, 9)) {
        const std::vector<std::string> legal = testutils::sortedMoveTexts(generateMoves<LEGAL>(board));
        const std::vector<std::string> illegal = testutils::sortedMoveTexts(generateMoves<ILLEGAL>(board));
        std::vector<std::string> merged;
        std::ranges::merge(legal, illegal, std::back_inserter(merged));
        std::vector<std::string> overlap;
        std::ranges::set_intersection(legal, illegal, std::back_inserter(overlap));

        EXPECT_THAT(overlap, IsEmpty());
        EXPECT_EQ(merged, testutils::sortedMoveTexts(generateMoves<ALL>(board)));
    }
}

TEST(GenFlagsSelection, IllegalMovesLeaveTheKingInCheck)
{
    for (const Bitboard& board : testutils::randomPositions(200, 10)) {
        const Color us = board.getSideToMove();
        for (const Move& move : generateMoves<ILLEGAL>(board)) {
            if (move.castle)
                continue; // castling through check is illegal without ending in check
            Bitboard next = board;
            next.makeMove(move);
            ASSERT_TRUE(isInCheck(next, us)) << moveToText(move) << " in " << testutils::toFen(board);
        }
    }
}

// --- Attacks and check detection --------------------------------------------

TEST(SquareAttacked, ByEachPieceType)
{
    const Bitboard board = fromFen("4k3/8/8/3p4/8/1n6/8/R3K1B1 w - - 0 1");

    EXPECT_TRUE(isSquareAttacked(board, E4, BLACK)) << "pawn d5 attacks e4";
    EXPECT_FALSE(isSquareAttacked(board, C6, BLACK)) << "a black pawn on d5 does not attack backwards";
    EXPECT_TRUE(isSquareAttacked(board, D2, BLACK)) << "knight b3";
    EXPECT_TRUE(isSquareAttacked(board, A8, WHITE)) << "rook a1 up the a-file";
    EXPECT_TRUE(isSquareAttacked(board, D4, WHITE)) << "bishop g1 along the diagonal";
    EXPECT_TRUE(isSquareAttacked(board, D7, BLACK)) << "king e8";
    EXPECT_FALSE(isSquareAttacked(board, H8, WHITE));
}

TEST(SquareAttacked, PawnsAttackForwardOnly)
{
    const Bitboard board = fromFen("4k3/8/8/3p4/3P4/8/8/4K3 w - - 0 1");

    EXPECT_TRUE(isSquareAttacked(board, C4, BLACK));
    EXPECT_TRUE(isSquareAttacked(board, E4, BLACK));
    EXPECT_FALSE(isSquareAttacked(board, C6, BLACK));
    EXPECT_TRUE(isSquareAttacked(board, C5, WHITE));
    EXPECT_FALSE(isSquareAttacked(board, C3, WHITE));
}

TEST(SquareAttacked, SlidersAreBlocked)
{
    const Bitboard board = fromFen("4k3/8/8/8/8/8/R1P5/4K3 w - - 0 1");

    EXPECT_TRUE(isSquareAttacked(board, B2, WHITE));
    EXPECT_TRUE(isSquareAttacked(board, C2, WHITE)) << "the blocker itself is attacked";
    EXPECT_FALSE(isSquareAttacked(board, H2, WHITE)) << "the c2 pawn blocks the rook";
}

TEST(SquareAttacked, MatchesTheAttackTablesOnRandomPositions)
{
    // isSquareAttacked(sq, by) must agree with "some piece of `by` attacks sq" computed piece by piece
    for (const Bitboard& board : testutils::randomPositions(100, 11)) {
        for (const Color by : {WHITE, BLACK}) {
            bitboardType expected = 0;
            for (const Square from : squaresOf(board.getColorPieces(by))) {
                const PieceType type = pieceType(board.getPieceAt(from));
                const bitboardType occ = board.getOccupied();
                switch (type) {
                    case PAWN: expected |= movegen::PAWN_ATTACKS[by][from]; break;
                    case KNIGHT: expected |= movegen::attacks<KNIGHT>(from, occ); break;
                    case BISHOP: expected |= movegen::attacks<BISHOP>(from, occ); break;
                    case ROOK: expected |= movegen::attacks<ROOK>(from, occ); break;
                    case QUEEN: expected |= movegen::attacks<QUEEN>(from, occ); break;
                    case KING: expected |= movegen::attacks<KING>(from, occ); break;
                }
            }
            for (Square sq = 0; sq < SQUARE_COUNT; ++sq)
                ASSERT_EQ(isSquareAttacked(board, sq, by), getBit(expected, sq)) << bitToSquare(sq) << " in " << testutils::toFen(board);
        }
    }
}

TEST(InCheck, Basics)
{
    EXPECT_FALSE(isInCheck(Bitboard{}, WHITE));
    EXPECT_FALSE(isInCheck(Bitboard{}, BLACK));
    EXPECT_TRUE(isInCheck(fromFen("4k3/8/8/8/8/8/8/4K2r w - - 0 1"), WHITE));
    EXPECT_FALSE(isInCheck(fromFen("4k3/8/8/8/8/8/8/4K2r w - - 0 1"), BLACK));
}

TEST(InCheck, WithoutAKingIsNeverInCheck)
{
    EXPECT_FALSE(isInCheck(fromFen("4k3/8/8/8/8/8/8/7r w - - 0 1"), WHITE));
}

/**
 * @file UciTest.cpp
 * @brief the UCI protocol driven line by line, in-process (protocol/UCI.hpp)
 *
 * The search runs on its own thread: every test that starts one waits for "bestmove"
 * with a timeout, so a deadlock shows up as a failure instead of a hung test run.
 *
 * @author Seb
 * @date 2026-12-11
**/

#include "TestUtils.hpp"
#include "engine/Bitboard.hpp"
#include "engine/Perft.hpp"
#include "engine/Types.hpp"
#include "engine/moveGeneration/MoveGenerator.hpp"
#include "protocol/UCI.hpp"
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <future>
#include <memory>
#include <random>
#include <regex>
#include <string>
#include <thread>
#include <vector>

using namespace std::chrono_literals;
using testing::HasSubstr;

namespace {

class UciSession : public testing::Test {
    protected:
        void send(std::string line) { this->uci->processLine(line); }

        // sends a command that may block and fails if it does not return in time
        bool sendWithin(const std::string& line, std::chrono::milliseconds timeout)
        {
            auto done = std::async(std::launch::async, [this, line] { this->send(line); });
            return done.wait_for(timeout) == std::future_status::ready;
        }

        [[nodiscard]] std::vector<std::string> lines() const { return this->out.lines(); }
        [[nodiscard]] std::size_t count(std::string_view prefix) const { return testutils::countLinesStartingWith(this->lines(), prefix); }

        [[nodiscard]] std::string lastLineStartingWith(std::string_view prefix) const
        {
            std::string found;
            for (const std::string& line : this->lines())
                if (line.starts_with(prefix))
                    found = line;
            return found;
        }

        std::uint64_t perft(int depth)
        {
            this->out.clear();
            this->send("go perft " + std::to_string(depth));
            const std::string line = this->lastLineStartingWith("Nodes searched: ");
            return line.empty() ? 0 : std::stoull(line.substr(16));
        }

        std::string waitBestMove(std::chrono::milliseconds timeout = 10s)
        {
            if (!this->out.waitForLine("bestmove", timeout))
                return "";
            return this->lastLineStartingWith("bestmove");
        }

        // declared first: outlives the protocol, whose destructor may still print a bestmove
        testutils::CoutCapture out;
        std::unique_ptr<protocol::UCI> uci = std::make_unique<protocol::UCI>();
};

const std::regex INFO_LINE(R"(info depth \d+ score (cp -?\d+|mate -?\d+) nodes \d+ nps \d+ time \d+ pv [a-h][1-8][a-h][1-8][qrbn]?)");
const std::regex BESTMOVE_LINE(R"(bestmove [a-h][1-8][a-h][1-8][qrbn]?)");

} // namespace

// --- Handshake and simple commands -------------------------------------------

TEST_F(UciSession, HandshakeIdentifiesTheEngine)
{
    const std::vector<std::string> handshake = this->lines();

    ASSERT_EQ(handshake.size(), 3U);
    EXPECT_EQ(handshake[0], "id name ArthurP");
    EXPECT_TRUE(handshake[1].starts_with("id author "));
    EXPECT_EQ(handshake[2], "uciok");
}

TEST_F(UciSession, IsReady)
{
    this->send("isready");
    EXPECT_EQ(this->lines().back(), "readyok");
}

TEST_F(UciSession, ExtraWhitespaceIsTolerated)
{
    this->send("   isready   ");
    EXPECT_EQ(this->count("readyok"), 1U);
}

TEST_F(UciSession, EmptyLinesAreIgnored)
{
    this->out.clear();
    this->send("");
    this->send("    ");
    EXPECT_TRUE(this->out.str().empty());
}

TEST_F(UciSession, UnknownCommandDoesNotBreakTheSession)
{
    this->send("xyzzy 1 2 3");
    this->send("isready");
    EXPECT_EQ(this->count("readyok"), 1U);
    EXPECT_EQ(this->count("bestmove"), 0U);
}

TEST_F(UciSession, OptionsAndDebugAreAccepted)
{
    this->out.clear();
    this->send("setoption name Hash value 16");
    this->send("debug on");
    this->send("debug off");
    EXPECT_TRUE(this->out.str().empty()) << this->out.str();
}

TEST_F(UciSession, RepeatedNewGamesStayResponsive)
{
    for (int i = 0; i < 50; ++i) {
        this->send("ucinewgame");
        this->send("isready");
    }
    EXPECT_EQ(this->count("readyok"), 50U);
}

// --- position ------------------------------------------------------------------

TEST_F(UciSession, StartPosition)
{
    this->send("position startpos");
    EXPECT_EQ(this->perft(1), 20U);
    EXPECT_EQ(this->perft(3), 8902U);
}

TEST_F(UciSession, StartPositionWithMoves)
{
    engine::Bitboard expected;
    testutils::playMoves(expected, {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5"});

    this->send("position startpos moves e2e4 e7e5 g1f3 b8c6 f1b5");
    EXPECT_EQ(this->perft(3), engine::perft(expected, 3));
}

TEST_F(UciSession, FenPosition)
{
    this->send("position fen " + std::string(testutils::KIWIPETE));
    EXPECT_EQ(this->perft(2), 2039U);
}

TEST_F(UciSession, FenPositionWithMovesIncludingCastlingAndPromotion)
{
    engine::Bitboard expected = testutils::fromFen(testutils::POSITION_4);
    testutils::playMoves(expected, {"g1h1", "b2a1q"});

    this->send("position fen " + std::string(testutils::POSITION_4) + " moves g1h1 b2a1q");
    EXPECT_EQ(this->perft(2), engine::perft(expected, 2));
}

TEST_F(UciSession, IllegalMoveKeepsThePositionReachedSoFar)
{
    this->send("position startpos moves e2e4 e2e4 d7d5");
    engine::Bitboard expected;
    testutils::playMoves(expected, {"e2e4"});
    EXPECT_EQ(this->perft(2), engine::perft(expected, 2));
}

TEST_F(UciSession, UnknownPositionKeywordKeepsThePreviousPosition)
{
    this->send("position fen " + std::string(testutils::KIWIPETE));
    this->send("position somewhere");
    EXPECT_EQ(this->perft(1), 48U);
}

TEST_F(UciSession, NewPositionReplacesThePreviousOne)
{
    this->send("position fen " + std::string(testutils::KIWIPETE));
    this->send("position startpos");
    EXPECT_EQ(this->perft(1), 20U);
}

TEST_F(UciSession, VeryLongMoveList)
{
    // a 300-ply random game sent in one command, like a GUI does late in a game
    std::mt19937 rng(71);
    engine::Bitboard board;
    std::string command = "position startpos moves";
    for (int ply = 0; ply < 300; ++ply) {
        const std::vector<engine::Move> moves = engine::movegen::generateMoves(board);
        if (moves.empty())
            break;
        const engine::Move& move = moves[rng() % moves.size()];
        command += " " + engine::moveToText(move);
        board.makeMove(move);
    }

    this->send(command);
    EXPECT_EQ(this->perft(2), engine::perft(board, 2));
}

// --- go perft ------------------------------------------------------------------

TEST_F(UciSession, PerftOutputMatchesStockfishFormat)
{
    this->send("position startpos");
    this->out.clear();
    this->send("go perft 2");

    const std::vector<std::string> output = this->lines();
    const std::regex moveLine(R"([a-h][1-8][a-h][1-8][qrbn]?: \d+)");
    std::size_t moveLines = 0;
    for (const std::string& line : output)
        moveLines += std::regex_match(line, moveLine) ? 1 : 0;
    EXPECT_EQ(moveLines, 20U);
    EXPECT_THAT(output, testing::Contains("a2a3: 20"));
    EXPECT_THAT(output, testing::Contains("Nodes searched: 400"));
    EXPECT_THAT(output, testing::Contains(""));
    EXPECT_EQ(this->count("Nodes/second: "), 1U);
}

TEST_F(UciSession, PerftWithoutDepthUsesDepthOne)
{
    this->send("position startpos");
    this->out.clear();
    this->send("go perft");
    EXPECT_EQ(this->lastLineStartingWith("Nodes searched: "), "Nodes searched: 20");
}

// --- go / search -----------------------------------------------------------------

TEST_F(UciSession, GoDepthPrintsInfoThenBestMove)
{
    this->send("position startpos");
    this->out.clear();
    this->send("go depth 3");

    const std::string best = this->waitBestMove();
    ASSERT_FALSE(best.empty()) << "no bestmove";
    EXPECT_TRUE(std::regex_match(best, BESTMOVE_LINE)) << best;

    std::vector<std::string> infos;
    for (const std::string& line : this->lines())
        if (line.starts_with("info"))
            infos.push_back(line);
    ASSERT_EQ(infos.size(), 3U);
    for (std::size_t i = 0; i < infos.size(); ++i) {
        EXPECT_TRUE(std::regex_match(infos[i], INFO_LINE)) << infos[i];
        EXPECT_THAT(infos[i], testing::StartsWith("info depth " + std::to_string(i + 1) + " "));
    }
}

TEST_F(UciSession, BestMoveIsLegal)
{
    this->send("position fen " + std::string(testutils::KIWIPETE));
    this->send("go depth 3");
    const std::string best = this->waitBestMove();

    ASSERT_FALSE(best.empty());
    EXPECT_THAT(testutils::legalMoveTexts(testutils::fromFen(testutils::KIWIPETE)), testing::Contains(best.substr(9)));
}

TEST_F(UciSession, MateIsReportedAsMateScore)
{
    this->send("position fen 6k1/5ppp/8/8/8/8/5PPP/R5K1 w - - 0 1");
    this->send("go depth 4");
    EXPECT_EQ(this->waitBestMove(), "bestmove a1a8");
    EXPECT_THAT(this->lastLineStartingWith("info"), HasSubstr("score mate 1"));
}

TEST_F(UciSession, NoLegalMoveStillAnswersBestMove)
{
    this->send("position startpos moves f2f3 e7e5 g2g4 d8h4");
    this->send("go depth 2");
    EXPECT_THAT(this->waitBestMove(), testing::StartsWith("bestmove"));
}

TEST_F(UciSession, GoNodes)
{
    this->send("position fen " + std::string(testutils::KIWIPETE));
    this->send("go nodes 5000");
    EXPECT_FALSE(this->waitBestMove().empty());
}

TEST_F(UciSession, GoMoveTime)
{
    const auto start = std::chrono::steady_clock::now();

    this->send("position startpos");
    this->send("go movetime 150");
    EXPECT_FALSE(this->waitBestMove(5s).empty());
    EXPECT_LT(std::chrono::steady_clock::now() - start, 2s);
}

TEST_F(UciSession, GoWithClock)
{
    this->send("position startpos moves e2e4");
    this->send("go wtime 1000 btime 1000 winc 0 binc 0");
    EXPECT_FALSE(this->waitBestMove(5s).empty());
}

TEST_F(UciSession, StopEndsAnInfiniteSearch)
{
    this->send("position startpos");
    this->send("go infinite");
    std::this_thread::sleep_for(100ms);
    EXPECT_EQ(this->count("bestmove"), 0U) << "infinite search ended by itself";

    this->send("stop");
    EXPECT_FALSE(this->waitBestMove(5s).empty());
    EXPECT_EQ(this->count("bestmove"), 1U);
}

TEST_F(UciSession, GoWithoutLimitsIsInfinite)
{
    this->send("position startpos");
    this->send("go");
    std::this_thread::sleep_for(150ms);
    EXPECT_EQ(this->count("bestmove"), 0U);
    this->send("stop");
    EXPECT_FALSE(this->waitBestMove(5s).empty());
}

TEST_F(UciSession, IsReadyIsAnsweredDuringASearch)
{
    this->send("position startpos");
    this->send("go infinite");
    this->send("isready");
    EXPECT_TRUE(this->out.waitForLine("readyok", 2s));
    EXPECT_EQ(this->count("bestmove"), 0U) << "isready must not end the search";
    this->send("stop");
    EXPECT_FALSE(this->waitBestMove(5s).empty());
}

TEST_F(UciSession, StopWithoutSearchIsHarmless)
{
    this->send("stop");
    this->send("isready");
    EXPECT_EQ(this->count("bestmove"), 0U);
    EXPECT_EQ(this->count("readyok"), 1U);
}

TEST_F(UciSession, QuitDuringASearchReturnsQuickly)
{
    this->send("position startpos");
    this->send("go infinite");
    ASSERT_TRUE(this->sendWithin("quit", 5s)) << "quit deadlocked";
    EXPECT_EQ(this->count("bestmove"), 1U) << "the interrupted search still answers";
}

TEST_F(UciSession, PositionAfterGoWaitsForTheSearchToFinish)
{
    this->send("position startpos");
    this->send("go depth 3");
    ASSERT_TRUE(this->sendWithin("position fen " + std::string(testutils::KIWIPETE), 10s));
    EXPECT_EQ(this->count("bestmove"), 1U);
    EXPECT_EQ(this->perft(1), 48U);
}

TEST_F(UciSession, ConsecutiveSearchesEachAnswerOnce)
{
    for (int i = 0; i < 5; ++i) {
        this->send("position startpos");
        this->send("go depth 2");
    }
    this->send("ucinewgame"); // waits for the last search
    EXPECT_EQ(this->count("bestmove"), 5U);
}

TEST_F(UciSession, DestroyingTheProtocolStopsTheSearch)
{
    this->send("position startpos");
    this->send("go infinite");
    auto destroyed = std::async(std::launch::async, [this] { this->uci.reset(); });
    ASSERT_EQ(destroyed.wait_for(5s), std::future_status::ready) << "destructor deadlocked";
    EXPECT_EQ(this->count("bestmove"), 1U);
}

// --- bench ---------------------------------------------------------------------

TEST_F(UciSession, BenchCommand)
{
    this->send("bench 1");
    EXPECT_EQ(this->count("Nodes searched: "), 1U);
    EXPECT_EQ(this->count("Nodes/second: "), 1U);
}

// --- `go` argument parsing (protocol::parseGoArguments) -------------------------------------

TEST(GoArguments, ClockAndIncrements)
{
    const engine::SearchLimits limits = protocol::parseGoArguments("wtime 61000 btime 59000 winc 1000 binc 900");

    EXPECT_EQ(limits.time[engine::WHITE], 61000);
    EXPECT_EQ(limits.time[engine::BLACK], 59000);
    EXPECT_EQ(limits.increment[engine::WHITE], 1000);
    EXPECT_EQ(limits.increment[engine::BLACK], 900);
    EXPECT_FALSE(limits.movesToGo.has_value());
    EXPECT_FALSE(limits.infinite);
}

TEST(GoArguments, MovesToGo)
{
    // found by tests/mutation.py: ignoring movestogo used to go unnoticed
    EXPECT_EQ(protocol::parseGoArguments("wtime 1000 btime 1000 movestogo 7").movesToGo, 7);
}

TEST(GoArguments, FixedLimits)
{
    EXPECT_EQ(protocol::parseGoArguments("movetime 250").moveTime, 250);
    EXPECT_EQ(protocol::parseGoArguments("depth 6").depth, 6);
    EXPECT_EQ(protocol::parseGoArguments("nodes 123456").nodes, 123456U);
}

TEST(GoArguments, WithoutLimitIsInfinite)
{
    EXPECT_TRUE(protocol::parseGoArguments("").infinite);
    EXPECT_TRUE(protocol::parseGoArguments("infinite").infinite);
    EXPECT_TRUE(protocol::parseGoArguments("ponder").infinite);
    EXPECT_TRUE(protocol::parseGoArguments("searchmoves e2e4 d2d4").infinite);
    EXPECT_FALSE(protocol::parseGoArguments("depth 3").infinite);
}

TEST(GoArguments, OrderAndUnknownTokensDoNotMatter)
{
    const engine::SearchLimits limits = protocol::parseGoArguments("foo depth 5 bar movetime 100 baz");

    EXPECT_EQ(limits.depth, 5);
    EXPECT_EQ(limits.moveTime, 100);
}

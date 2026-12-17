/**
 * @file TestUtils.hpp
 * @brief helpers shared by every test: FEN tools, move lookup, random positions, stream capture
 *
 * @author Seb
 * @date 2026-12-11
**/

#ifndef TESTUTILS_HPP_
#define TESTUTILS_HPP_

#include "engine/Bitboard.hpp"
#include "engine/Types.hpp"
#include <chrono>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <iosfwd>
#include <mutex>
#include <optional>
#include <sstream>
#include <streambuf>
#include <string>
#include <string_view>
#include <vector>

namespace testutils {

// Reference positions (https://www.chessprogramming.org/Perft_Results)
inline constexpr std::string_view STARTPOS = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
inline constexpr std::string_view KIWIPETE = "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";
inline constexpr std::string_view POSITION_3 = "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1";
inline constexpr std::string_view POSITION_4 = "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1";
inline constexpr std::string_view POSITION_5 = "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8";
inline constexpr std::string_view POSITION_6 = "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10";

[[nodiscard]] std::vector<std::string_view> referencePositions();

// --- Positions --------------------------------------------------------------
[[nodiscard]] engine::Bitboard fromFen(std::string_view fen);
// first four FEN fields (placement, side, castling, en passant) of a board
[[nodiscard]] std::string toFen(const engine::Bitboard& board);
// first four fields of a FEN, to compare with toFen()
[[nodiscard]] std::string fenPrefix(std::string_view fen);
// same position with colors swapped and the board flipped vertically
[[nodiscard]] std::string mirrorFen(std::string_view fen);

// --- Moves ------------------------------------------------------------------
[[nodiscard]] std::vector<std::string> moveTexts(const std::vector<engine::Move>& moves);
[[nodiscard]] std::vector<std::string> sortedMoveTexts(const std::vector<engine::Move>& moves);
[[nodiscard]] std::vector<std::string> legalMoveTexts(const engine::Bitboard& board);
[[nodiscard]] std::optional<engine::Move> findLegalMove(const engine::Bitboard& board, std::string_view uci);
// plays a legal move given in UCI notation, fails the current test if it is not legal
void playMoves(engine::Bitboard& board, std::initializer_list<std::string_view> moves);

// --- Random positions -------------------------------------------------------
// positions reached by random legal games from the reference positions, deterministic for a seed
[[nodiscard]] std::vector<engine::Bitboard> randomPositions(std::size_t count, std::uint32_t seed, int maxPlies = 80);
// calls `visit` on every position of `games` random games (from the start position)
void forEachRandomGamePosition(int games, std::uint32_t seed, int maxPlies, const std::function<void(const engine::Bitboard&, const engine::Move&, const engine::Bitboard&)>& visit);

// --- Attack reference -------------------------------------------------------
// slow but obviously correct slider attacks, to check the fast tables against
[[nodiscard]] engine::bitboardType naiveSlidingAttacks(engine::Square sq, engine::bitboardType occupied, bool diagonal);

// --- Files ------------------------------------------------------------------
[[nodiscard]] std::string dataPath(std::string_view file);

// --- Output capture ---------------------------------------------------------
// thread-safe string sink: the search thread writes while the test polls
class LockedStringBuf : public std::streambuf {
    public:
        [[nodiscard]] std::string str() const;
        void clear();

    protected:
        int_type overflow(int_type c) override;
        std::streamsize xsputn(const char* s, std::streamsize n) override;

    private:
        mutable std::mutex mutex;
        std::string data;
};

// redirects std::cout for its lifetime
class CoutCapture {
    public:
        CoutCapture();
        ~CoutCapture();
        CoutCapture(const CoutCapture&) = delete;
        CoutCapture& operator=(const CoutCapture&) = delete;
        CoutCapture(CoutCapture&&) = delete;
        CoutCapture& operator=(CoutCapture&&) = delete;

        [[nodiscard]] std::string str() const { return this->buffer.str(); }
        [[nodiscard]] std::vector<std::string> lines() const;
        void clear() { this->buffer.clear(); }
        // waits until a line starting with `prefix` appears, returns false on timeout
        [[nodiscard]] bool waitForLine(std::string_view prefix, std::chrono::milliseconds timeout = std::chrono::seconds(10)) const;

    private:
        LockedStringBuf buffer;
        std::streambuf* previous;
};

// feeds std::cin from a string for its lifetime
class CinFeed {
    public:
        explicit CinFeed(const std::string& input);
        ~CinFeed();
        CinFeed(const CinFeed&) = delete;
        CinFeed& operator=(const CinFeed&) = delete;
        CinFeed(CinFeed&&) = delete;
        CinFeed& operator=(CinFeed&&) = delete;

    private:
        std::istringstream stream;
        std::streambuf* previous;
};

[[nodiscard]] std::vector<std::string> splitLines(const std::string& text);
[[nodiscard]] std::size_t countLinesStartingWith(const std::vector<std::string>& lines, std::string_view prefix);

} // namespace testutils

#endif /* TESTUTILS_HPP_ */

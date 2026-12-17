/**
 * @file TestUtils.cpp
 * @brief helpers shared by every test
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
#include <array>
#include <cctype>
#include <chrono>
#include <iostream>
#include <mutex>
#include <random>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace testutils {

std::vector<std::string_view> referencePositions()
{
    return {STARTPOS, KIWIPETE, POSITION_3, POSITION_4, POSITION_5, POSITION_6};
}

engine::Bitboard fromFen(std::string_view fen)
{
    engine::Bitboard board;

    board.loadFEN(fen);
    return board;
}

std::string toFen(const engine::Bitboard& board)
{
    static constexpr std::string_view pieceChars = ".PNBRQKpnbrqk";
    std::string fen;

    for (int rank = 7; rank >= 0; --rank) {
        int empty = 0;
        for (int file = 0; file < 8; ++file) {
            const engine::Piece piece = board.getPieceAt(engine::makeSquare(file, rank));
            if (piece == engine::EMPTY) {
                ++empty;
                continue;
            }
            if (empty > 0)
                fen += std::to_string(empty);
            empty = 0;
            fen += pieceChars[piece];
        }
        if (empty > 0)
            fen += std::to_string(empty);
        if (rank > 0)
            fen += '/';
    }

    fen += board.getSideToMove() == engine::WHITE ? " w " : " b ";
    const engine::CastlingRights rights = board.getCastlingRights();
    std::string castling;
    if ((rights & engine::WHITE_KINGSIDE) != 0)
        castling += 'K';
    if ((rights & engine::WHITE_QUEENSIDE) != 0)
        castling += 'Q';
    if ((rights & engine::BLACK_KINGSIDE) != 0)
        castling += 'k';
    if ((rights & engine::BLACK_QUEENSIDE) != 0)
        castling += 'q';
    fen += castling.empty() ? "-" : castling;
    fen += ' ';
    const engine::Square ep = board.getEnPassantSquare();
    fen += ep == engine::NO_SQUARE ? "-" : engine::bitToSquare(ep);
    return fen;
}

std::string fenPrefix(std::string_view fen)
{
    std::istringstream iss{std::string{fen}};
    std::string placement;
    std::string side;
    std::string castling;
    std::string ep;

    iss >> placement >> side >> castling >> ep;
    return placement + ' ' + side + ' ' + castling + ' ' + ep;
}

std::string mirrorFen(std::string_view fen)
{
    std::istringstream iss{std::string{fen}};
    std::string placement;
    std::string side = "w";
    std::string castling = "-";
    std::string ep = "-";
    std::string rest;

    iss >> placement >> side >> castling >> ep;
    std::getline(iss, rest);

    std::vector<std::string> ranks;
    std::stringstream ranksStream(placement);
    for (std::string rank; std::getline(ranksStream, rank, '/');)
        ranks.push_back(rank);
    std::ranges::reverse(ranks);

    std::string mirrored;
    for (std::size_t i = 0; i < ranks.size(); ++i) {
        for (const char c : ranks[i])
            mirrored += std::isupper(static_cast<unsigned char>(c)) != 0 ? static_cast<char>(std::tolower(static_cast<unsigned char>(c))) : static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (i + 1 < ranks.size())
            mirrored += '/';
    }

    std::string rights;
    for (const char c : std::string_view{"KQkq"}) {
        const char source = std::isupper(static_cast<unsigned char>(c)) != 0 ? static_cast<char>(std::tolower(static_cast<unsigned char>(c))) : static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (castling.find(source) != std::string::npos)
            rights += c;
    }
    if (ep.size() == 2)
        ep[1] = static_cast<char>('1' + ('8' - ep[1]));

    return mirrored + (side == "w" ? " b " : " w ") + (rights.empty() ? "-" : rights) + ' ' + ep + rest;
}

std::vector<std::string> moveTexts(const std::vector<engine::Move>& moves)
{
    std::vector<std::string> texts;

    texts.reserve(moves.size());
    for (const engine::Move& move : moves)
        texts.push_back(engine::moveToText(move));
    return texts;
}

std::vector<std::string> sortedMoveTexts(const std::vector<engine::Move>& moves)
{
    std::vector<std::string> texts = moveTexts(moves);

    std::ranges::sort(texts);
    return texts;
}

std::vector<std::string> legalMoveTexts(const engine::Bitboard& board)
{
    return sortedMoveTexts(engine::movegen::generateMoves(board));
}

std::optional<engine::Move> findLegalMove(const engine::Bitboard& board, std::string_view uci)
{
    for (const engine::Move& move : engine::movegen::generateMoves(board))
        if (engine::moveToText(move) == uci)
            return move;
    return std::nullopt;
}

void playMoves(engine::Bitboard& board, std::initializer_list<std::string_view> moves)
{
    for (const std::string_view text : moves) {
        const std::optional<engine::Move> move = findLegalMove(board, text);
        if (!move) {
            ADD_FAILURE() << "move " << text << " is not legal in " << toFen(board);
            return;
        }
        board.makeMove(*move);
    }
}

std::vector<engine::Bitboard> randomPositions(std::size_t count, std::uint32_t seed, int maxPlies)
{
    // std::mt19937 output is specified by the standard: same positions on every platform
    std::mt19937 rng(seed);
    const std::vector<std::string_view> starts = referencePositions();
    std::vector<engine::Bitboard> positions;

    positions.reserve(count);
    while (positions.size() < count) {
        engine::Bitboard board = fromFen(starts[positions.size() % starts.size()]);
        const auto plies = static_cast<int>(rng() % static_cast<std::uint32_t>(maxPlies + 1));
        for (int ply = 0; ply < plies; ++ply) {
            const std::vector<engine::Move> moves = engine::movegen::generateMoves(board);
            if (moves.empty())
                break;
            board.makeMove(moves[rng() % moves.size()]);
        }
        positions.push_back(board);
    }
    return positions;
}

void forEachRandomGamePosition(int games, std::uint32_t seed, int maxPlies, const std::function<void(const engine::Bitboard&, const engine::Move&, const engine::Bitboard&)>& visit)
{
    std::mt19937 rng(seed);

    for (int game = 0; game < games; ++game) {
        engine::Bitboard board;
        for (int ply = 0; ply < maxPlies; ++ply) {
            const std::vector<engine::Move> moves = engine::movegen::generateMoves(board);
            if (moves.empty())
                break;
            const engine::Move& move = moves[rng() % moves.size()];
            engine::Bitboard next = board;
            next.makeMove(move);
            visit(board, move, next);
            board = next;
        }
    }
}

engine::bitboardType naiveSlidingAttacks(engine::Square sq, engine::bitboardType occupied, bool diagonal)
{
    static constexpr std::array<std::pair<int, int>, 4> straight = {{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};
    static constexpr std::array<std::pair<int, int>, 4> diagonals = {{{1, 1}, {1, -1}, {-1, 1}, {-1, -1}}};
    engine::bitboardType attacks = 0;

    for (const auto& [df, dr] : diagonal ? diagonals : straight) {
        int file = engine::fileOf(sq) + df;
        int rank = engine::rankOf(sq) + dr;
        while (engine::isOnBoard(file, rank)) {
            const engine::Square target = engine::makeSquare(file, rank);
            engine::setBit(attacks, target);
            if (engine::getBit(occupied, target))
                break;
            file += df;
            rank += dr;
        }
    }
    return attacks;
}

std::string dataPath(std::string_view file)
{
    return std::string(ARTHURP_TEST_DATA_DIR) + "/" + std::string(file);
}

// --- Output capture ---------------------------------------------------------

std::string LockedStringBuf::str() const
{
    const std::scoped_lock lock(this->mutex);
    return this->data;
}

void LockedStringBuf::clear()
{
    const std::scoped_lock lock(this->mutex);
    this->data.clear();
}

LockedStringBuf::int_type LockedStringBuf::overflow(int_type c)
{
    if (traits_type::eq_int_type(c, traits_type::eof()))
        return traits_type::not_eof(c);
    const std::scoped_lock lock(this->mutex);
    this->data.push_back(traits_type::to_char_type(c));
    return c;
}

std::streamsize LockedStringBuf::xsputn(const char* s, std::streamsize n)
{
    const std::scoped_lock lock(this->mutex);
    this->data.append(s, static_cast<std::size_t>(n));
    return n;
}

CoutCapture::CoutCapture()
    : previous(std::cout.rdbuf(&this->buffer))
{
}

CoutCapture::~CoutCapture()
{
    std::cout.rdbuf(this->previous);
}

std::vector<std::string> CoutCapture::lines() const
{
    return splitLines(this->str());
}

bool CoutCapture::waitForLine(std::string_view prefix, std::chrono::milliseconds timeout) const
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;

    while (std::chrono::steady_clock::now() < deadline) {
        if (countLinesStartingWith(this->lines(), prefix) > 0)
            return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return countLinesStartingWith(this->lines(), prefix) > 0;
}

CinFeed::CinFeed(const std::string& input)
    : stream(input), previous(std::cin.rdbuf(this->stream.rdbuf()))
{
    std::cin.clear();
}

CinFeed::~CinFeed()
{
    std::cin.rdbuf(this->previous);
    std::cin.clear();
}

std::vector<std::string> splitLines(const std::string& text)
{
    std::vector<std::string> lines;
    std::istringstream iss(text);

    for (std::string line; std::getline(iss, line);) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        lines.push_back(line);
    }
    return lines;
}

std::size_t countLinesStartingWith(const std::vector<std::string>& lines, std::string_view prefix)
{
    return static_cast<std::size_t>(std::ranges::count_if(lines, [prefix](const std::string& line) { return line.starts_with(prefix); }));
}

} // namespace testutils

/**
 * @file Perft.cpp
 * @brief perft and divide, used to validate the move generator against known node counts
 *
 * @author Seb
 * @date 2026-12-11
**/

#include "engine/Perft.hpp"
#include "engine/Bitboard.hpp"
#include "engine/Types.hpp"
#include "engine/moveGeneration/MoveGenerator.hpp"
#include <cstdint>
#include <vector>

std::uint64_t engine::perft(const Bitboard& board, int depth)
{
    if (depth <= 0)
        return 1;

    const std::vector<Move> moves = movegen::generateMoves(board);
    if (depth == 1)
        return moves.size();

    std::uint64_t nodes = 0;
    for (const Move& move : moves) {
        Bitboard next = board;
        next.makeMove(move);
        nodes += perft(next, depth - 1);
    }
    return nodes;
}

std::vector<engine::PerftEntry> engine::divide(const Bitboard& board, int depth)
{
    std::vector<PerftEntry> entries;

    if (depth <= 0)
        return entries;
    for (const Move& move : movegen::generateMoves(board)) {
        Bitboard next = board;
        next.makeMove(move);
        entries.push_back(PerftEntry{.move = move, .nodes = perft(next, depth - 1)});
    }
    return entries;
}

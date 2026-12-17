/**
 * @file Perft.hpp
 * @brief perft: counts the leaves of the legal move tree, the reference test of a move generator
 *
 * @author Seb
 * @date 2026-12-11
**/

#ifndef PERFT_HPP_
#define PERFT_HPP_

#include "engine/Bitboard.hpp"
#include "engine/Types.hpp"
#include <cstdint>
#include <vector>

namespace engine {

struct PerftEntry {
    Move move;
    std::uint64_t nodes = 0;
};

[[nodiscard]] std::uint64_t perft(const Bitboard& board, int depth);
[[nodiscard]] std::vector<PerftEntry> divide(const Bitboard& board, int depth);

} // namespace engine

#endif /* PERFT_HPP_ */

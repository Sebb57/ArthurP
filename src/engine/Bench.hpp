/**
 * @file Bench.hpp
 * @brief fixed-depth search over a fixed set of positions: a deterministic node signature and a speed measure
 *
 * @author Seb
 * @date 2026-12-11
**/

#ifndef BENCH_HPP_
#define BENCH_HPP_

#include <cstddef>
#include <cstdint>
#include <ostream>
#include <span>
#include <string_view>

namespace engine::bench {

inline constexpr int DEFAULT_DEPTH = 5;

struct Result {
    std::uint64_t nodes = 0;
    std::int64_t timeMs = 0;
    std::size_t positions = 0;

    [[nodiscard]] std::uint64_t nps() const;
};

[[nodiscard]] std::span<const std::string_view> positions();
Result run(int depth, std::ostream& out);

} // namespace engine::bench

#endif /* BENCH_HPP_ */

/**
 * @file Epd.hpp
 * @brief reader for the perft EPD files of tests/data (FEN ;D1 n ;D2 n ... ;id "name")
 *
 * @author Seb
 * @date 2026-12-11
**/

#ifndef EPD_HPP_
#define EPD_HPP_

#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

namespace testutils {

struct PerftRecord {
    std::string fen;
    std::string id;
    std::vector<std::pair<int, std::uint64_t>> depths; // (depth, expected nodes)
};

// one perft check: a position, a depth and the expected node count
struct PerftCase {
    std::string id;
    std::string fen;
    int depth = 0;
    std::uint64_t nodes = 0;
};

// readable GoogleTest output (otherwise the raw bytes, padding included, are printed)
void PrintTo(const PerftCase& perftCase, std::ostream* os);

[[nodiscard]] std::vector<PerftRecord> readPerftEpd(const std::string& path);
// flattens records into one case per depth, keeping those with min < nodes <= max
[[nodiscard]] std::vector<PerftCase> perftCases(const std::vector<PerftRecord>& records, std::uint64_t minNodes, std::uint64_t maxNodes);

} // namespace testutils

#endif /* EPD_HPP_ */

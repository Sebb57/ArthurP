/**
 * @file Epd.cpp
 * @brief reader for the perft EPD files of tests/data
 *
 * @author Seb
 * @date 2026-12-11
**/

#include "Epd.hpp"
#include <ostream>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

std::string trim(const std::string& text)
{
    const auto begin = text.find_first_not_of(" \t\r");
    const auto end = text.find_last_not_of(" \t\r");
    return begin == std::string::npos ? "" : text.substr(begin, end - begin + 1);
}

} // namespace

namespace testutils {

std::vector<PerftRecord> readPerftEpd(const std::string& path)
{
    std::ifstream file(path);
    std::vector<PerftRecord> records;

    if (!file)
        throw std::runtime_error("cannot open " + path);
    for (std::string line; std::getline(file, line);) {
        line = trim(line);
        if (line.empty() || line.front() == '#')
            continue;

        std::istringstream fields(line);
        std::string field;
        PerftRecord record;
        std::getline(fields, field, ';');
        record.fen = trim(field);
        while (std::getline(fields, field, ';')) {
            field = trim(field);
            if (field.starts_with("id ")) {
                record.id = trim(field.substr(3));
                if (record.id.size() >= 2 && record.id.front() == '"')
                    record.id = record.id.substr(1, record.id.size() - 2);
            } else if (field.starts_with('D')) {
                std::istringstream entry(field.substr(1));
                int depth = 0;
                std::uint64_t nodes = 0;
                entry >> depth >> nodes;
                record.depths.emplace_back(depth, nodes);
            }
        }
        records.push_back(record);
    }
    return records;
}

std::vector<PerftCase> perftCases(const std::vector<PerftRecord>& records, std::uint64_t minNodes, std::uint64_t maxNodes)
{
    std::vector<PerftCase> cases;

    for (const PerftRecord& record : records)
        for (const auto& [depth, nodes] : record.depths)
            if (nodes > minNodes && nodes <= maxNodes)
                cases.push_back(PerftCase{.id = record.id, .fen = record.fen, .depth = depth, .nodes = nodes});
    return cases;
}

void PrintTo(const PerftCase& perftCase, std::ostream* os)
{
    *os << perftCase.id << " depth " << perftCase.depth << " (" << perftCase.nodes << " nodes): " << perftCase.fen;
}

} // namespace testutils

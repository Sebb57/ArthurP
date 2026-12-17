/**
 * @file main.cpp
 * @brief main entrypoint
 *
 * @author Seb
 * @date 2026-07-14
**/

#include "protocol/ProtocolFactory.hpp"
#include "constants.hpp"
#include "engine/Bench.hpp"
#include "utils/Logger.hpp"
#include <charconv>
#include <cstddef>
#include <exception>
#include <iostream>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <system_error>

namespace {

// `ArthurP bench [depth]`: runs the bench and exits, without reading stdin
int runCommandLine(std::span<char*> args)
{
    const std::string_view command = args[0];
    int depth = engine::bench::DEFAULT_DEPTH;

    if (command != "bench") {
        std::cerr << "usage: ArthurP [bench [depth]]" << std::endl;
        return constants::FAILURE;
    }
    if (args.size() > 1) {
        const std::string_view text = args[1];
        const char* const first = std::to_address(text.begin());
        const char* const last = std::to_address(text.end());
        const auto [end, error] = std::from_chars(first, last, depth);
        if (error != std::errc{} || end != last || depth < 1) {
            std::cerr << "bench: invalid depth '" << text << "'" << std::endl;
            return constants::FAILURE;
        }
    }
    (void)engine::bench::run(depth, std::cout);
    return constants::SUCCESS;
}

} // namespace

int main(int argc, char** argv)
{
    try {
        const std::span<char*> args(argv, static_cast<std::size_t>(argc));
        if (args.size() > 1)
            return runCommandLine(args.subspan(1));

        utils::Logger::get().open(constants::LOG_FILE);
        std::string protocolName; 
        std::getline(std::cin, protocolName);
        auto protocol = protocol::ProtocolFactory::createProtocol(protocolName);

        protocol->run();

        return constants::SUCCESS;
    } catch (std::exception& e) {
        std::cout << e.what() << std::endl;  
        return constants::FAILURE;
    }
}

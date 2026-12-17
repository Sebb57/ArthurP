/**
 * @file ProtocolTest.cpp
 * @brief protocol factory and the stdin main loop (protocol/ProtocolFactory.hpp, protocol/AProtocol.hpp)
 *
 * @author Seb
 * @date 2026-12-11
**/

#include "TestUtils.hpp"
#include "protocol/AProtocol.hpp"
#include "protocol/IProtocol.hpp"
#include "protocol/ProtocolFactory.hpp"
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <memory>
#include <string>

using protocol::ProtocolFactory;
using testing::Contains;
using testing::HasSubstr;

TEST(ProtocolFactory, CreatesUci)
{
    const testutils::CoutCapture out;
    std::string name = "uci";

    const std::unique_ptr<protocol::IProtocol> uci = ProtocolFactory::createProtocol(name);
    ASSERT_NE(uci, nullptr);
    EXPECT_THAT(out.lines(), Contains("uciok"));
}

TEST(ProtocolFactory, RejectsUnknownProtocols)
{
    for (std::string name : {"xboard", "", "UCI", "uci "}) {
        try {
            (void)ProtocolFactory::createProtocol(name);
            ADD_FAILURE() << "'" << name << "' was accepted";
        } catch (const ProtocolFactory::UnknownProtocol& e) {
            EXPECT_EQ(std::string(e.what()), "Unknown protocol : '" + name + "'");
        }
    }
}

TEST(ProtocolFactory, ErrorsShareOneBaseClass)
{
    std::string name = "winboard";

    EXPECT_THROW((void)ProtocolFactory::createProtocol(name), ProtocolFactory::FactoryException);
    EXPECT_THROW((void)ProtocolFactory::createProtocol(name), std::exception);
}

TEST(ProtocolLoop, RunsUntilQuit)
{
    const testutils::CoutCapture out;
    const testutils::CinFeed in("isready\nposition startpos moves e2e4\ngo perft 1\nquit\nisready\n");
    std::string name = "uci";

    ProtocolFactory::createProtocol(name)->run();
    EXPECT_EQ(testutils::countLinesStartingWith(out.lines(), "readyok"), 1U) << "nothing is read after quit";
    EXPECT_THAT(out.lines(), Contains("Nodes searched: 20"));
}

TEST(ProtocolLoop, EndsAtEndOfInput)
{
    const testutils::CoutCapture out;
    const testutils::CinFeed in("isready\n");
    std::string name = "uci";

    ProtocolFactory::createProtocol(name)->run();
    EXPECT_EQ(testutils::countLinesStartingWith(out.lines(), "readyok"), 1U);
}

TEST(ProtocolLoop, PlaysAShortGameLikeAGui)
{
    const testutils::CoutCapture out;
    const testutils::CinFeed in(
        "ucinewgame\nisready\n"
        "position startpos\ngo depth 2\n"
        "position startpos moves e2e4 e7e5\ngo depth 2\n"
        "position startpos moves e2e4 e7e5 g1f3 b8c6\ngo depth 2\n"
        "quit\n");
    std::string name = "uci";

    ProtocolFactory::createProtocol(name)->run();
    EXPECT_EQ(testutils::countLinesStartingWith(out.lines(), "bestmove "), 3U);
}

TEST(ProtocolLoop, WindowsLineEndingsAreTolerated)
{
    const testutils::CoutCapture out;
    const testutils::CinFeed in("isready\r\nquit\r\n");
    std::string name = "uci";

    ProtocolFactory::createProtocol(name)->run();
    EXPECT_EQ(testutils::countLinesStartingWith(out.lines(), "readyok"), 1U);
}

namespace {

struct Counter {
    int calls = 0;
    std::string last;
    void handle(std::string& arg)
    {
        ++this->calls;
        this->last = arg;
    }
};

} // namespace

TEST(BindMember, ForwardsTheArgumentToTheMember)
{
    Counter counter;
    const protocol::Handler handler = protocol::bindMember<Counter, &Counter::handle>(&counter);
    std::string arg = "depth 5";

    handler(arg);
    EXPECT_EQ(counter.calls, 1);
    EXPECT_EQ(counter.last, "depth 5");
}

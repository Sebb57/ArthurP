/**
 * @file LoggerTest.cpp
 * @brief logger sinks, levels, format and thread safety (utils/Logger.hpp)
 *
 * @author Seb
 * @date 2026-12-11
**/

#include "TestUtils.hpp"
#include "utils/Logger.hpp"
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using utils::Logger;
using Level = utils::Logger::Level;

namespace {

std::string readFile(const std::filesystem::path& path)
{
    std::ifstream file(path);
    std::stringstream content;

    content << file.rdbuf();
    return content.str();
}

class LoggerFile : public testing::Test {
    protected:
        void SetUp() override
        {
            const auto* info = testing::UnitTest::GetInstance()->current_test_info();
            this->path = std::filesystem::temp_directory_path() / (std::string("arthurp_logger_") + info->name() + ".log");
            std::filesystem::remove(this->path);
        }
        void TearDown() override { std::filesystem::remove(this->path); }

        std::filesystem::path path;
};

} // namespace

TEST(Logger, WithoutSinkNothingIsEnabled)
{
    const Logger logger;

    EXPECT_FALSE(logger.isEnabled(Level::ERROR));
}

TEST(Logger, LineFormatHasTimeLevelAndMessage)
{
    std::ostringstream out;
    Logger logger(out);

    logger.info("hello {}", 42);
    EXPECT_TRUE(std::regex_match(out.str(), std::regex(R"(\[\d{2}:\d{2}:\d{2}\.\d{3}\] \[INFO \] hello 42\n)"))) << out.str();
}

TEST(Logger, EveryLevelHasItsTag)
{
    std::ostringstream out;
    Logger logger(out);

    logger.debug("d");
    logger.info("i");
    logger.warn("w");
    logger.error("e");
    const std::vector<std::string> lines = testutils::splitLines(out.str());
    ASSERT_EQ(lines.size(), 4U);
    EXPECT_THAT(lines[0], testing::HasSubstr("[DEBUG] d"));
    EXPECT_THAT(lines[1], testing::HasSubstr("[INFO ] i"));
    EXPECT_THAT(lines[2], testing::HasSubstr("[WARN ] w"));
    EXPECT_THAT(lines[3], testing::HasSubstr("[ERROR] e"));
}

TEST(Logger, LevelFiltersLowerLevels)
{
    std::ostringstream out;
    Logger logger(out, Level::WARN);

    EXPECT_FALSE(logger.isEnabled(Level::DEBUG));
    EXPECT_FALSE(logger.isEnabled(Level::INFO));
    EXPECT_TRUE(logger.isEnabled(Level::WARN));
    EXPECT_TRUE(logger.isEnabled(Level::ERROR));
    logger.info("hidden");
    logger.error("shown");
    EXPECT_THAT(out.str(), testing::Not(testing::HasSubstr("hidden")));
    EXPECT_THAT(out.str(), testing::HasSubstr("shown"));
}

TEST(Logger, LevelNoneSilencesEverything)
{
    std::ostringstream out;
    Logger logger(out);

    logger.setLevel(Level::NONE);
    logger.error("nothing");
    EXPECT_TRUE(out.str().empty());
    EXPECT_FALSE(logger.isEnabled(Level::NONE)) << "NONE is never a level to log at";
}

TEST(Logger, NameIsAddedToEveryLine)
{
    std::ostringstream out;
    Logger logger(out);

    logger.setName("search");
    logger.warn("x");
    EXPECT_THAT(out.str(), testing::HasSubstr("[WARN ] [search] x"));
}

TEST(Logger, CloseStopsLogging)
{
    std::ostringstream out;
    Logger logger(out);

    logger.close();
    logger.error("after close");
    EXPECT_TRUE(out.str().empty());
}

TEST(Logger, FormatsArguments)
{
    std::ostringstream out;
    Logger logger(out);

    logger.info("{} + {} = {:>3}", 1, 2.5, "x");
    EXPECT_THAT(out.str(), testing::HasSubstr("1 + 2.5 =   x"));
}

TEST(Logger, SingletonIsUnique)
{
    EXPECT_EQ(&Logger::get(), &Logger::get());
}

TEST_F(LoggerFile, WritesToAFile)
{
    {
        Logger logger(this->path.string());
        logger.info("to file");
    }
    EXPECT_THAT(readFile(this->path), testing::HasSubstr("[INFO ] to file"));
}

TEST_F(LoggerFile, TruncatesByDefaultAndAppendsOnRequest)
{
    Logger logger;

    logger.open(this->path.string());
    logger.info("first");
    logger.open(this->path.string());
    logger.info("second");
    EXPECT_THAT(readFile(this->path), testing::Not(testing::HasSubstr("first")));

    logger.open(this->path.string(), true);
    logger.info("third");
    logger.close();
    const std::string content = readFile(this->path);
    EXPECT_THAT(content, testing::HasSubstr("second"));
    EXPECT_THAT(content, testing::HasSubstr("third"));
}

TEST_F(LoggerFile, SwitchingToAStreamClosesTheFile)
{
    std::ostringstream out;
    Logger logger(this->path.string());

    logger.setStream(out);
    logger.info("to stream");
    EXPECT_THAT(out.str(), testing::HasSubstr("to stream"));
    EXPECT_THAT(readFile(this->path), testing::Not(testing::HasSubstr("to stream")));
}

TEST(Logger, UnwritablePathDisablesTheLogger)
{
    Logger logger;

    logger.open("/nonexistent-directory/arthurp/test.log");
    EXPECT_FALSE(logger.isEnabled(Level::ERROR));
    logger.error("must not crash");
}

TEST(Logger, ConcurrentWritesNeverInterleave)
{
    std::ostringstream out;
    Logger logger(out);
    constexpr int threads = 8;
    constexpr int linesPerThread = 500;
    std::vector<std::jthread> workers;

    for (int t = 0; t < threads; ++t)
        workers.emplace_back([&logger, t] {
            for (int i = 0; i < linesPerThread; ++i)
                logger.info("thread {} line {} end", t, i);
        });
    workers.clear(); // joins

    const std::vector<std::string> lines = testutils::splitLines(out.str());
    ASSERT_EQ(lines.size(), static_cast<std::size_t>(threads * linesPerThread));
    const std::regex wellFormed(R"(\[\d{2}:\d{2}:\d{2}\.\d{3}\] \[INFO \] thread \d+ line \d+ end)");
    for (const std::string& line : lines)
        ASSERT_TRUE(std::regex_match(line, wellFormed)) << line;
}

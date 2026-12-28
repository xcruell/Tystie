#include <array>
#include <fstream>
#include <vector>

#include <Windows.h>
#include <CppUnitTest.h>

#include "Logs/LogClassifier.h"
#include "Logs/LogFollower.h"
#include "TestFolder.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace std::chrono_literals;

namespace tystie::tests
{

namespace
{

LogLevel LevelOf(std::string_view line, LogLevel previous = LogLevel::None)
{
    return ClassifyLogLine(line, previous).level;
}

void AssertLevel(LogLevel expected, std::initializer_list<std::string_view> lines)
{
    for (const std::string_view line : lines)
    {
        Assert::IsTrue(LevelOf(line) == expected, std::wstring{line.begin(), line.end()}.c_str());
    }
}

// Follows one file and collects what arrives.
class Reader
{
public:
    explicit Reader(std::filesystem::path path) : m_path{std::move(path)}
    {
        m_follower.Follow(m_path.wstring(), TextEncoding::Western);
    }

    // Waits until the whole text is expected.
    void Expect(std::string_view expected)
    {
        const auto end = std::chrono::steady_clock::now() + 5s;
        while (m_text != expected && std::chrono::steady_clock::now() < end)
        {
            std::this_thread::sleep_for(5ms);
            Take();
        }
        Assert::AreEqual(std::string{expected}, m_text);
    }

    void Take()
    {
        const LogUpdate update = m_follower.Take(m_path.wstring());
        if (update.startsOver)
        {
            m_text.clear();
        }
        m_text += update.text;
        encoding = update.encoding;
        if (update.error)
        {
            ++errors;
        }
    }

    TextEncoding encoding;
    int errors{};

private:
    std::filesystem::path m_path;
    std::string m_text;
    LogFollower m_follower{[](const std::wstring&) {}, [] { Assert::Fail(L"Unexpected error"); }, 10ms};
};

void Append(const std::filesystem::path& path, std::string_view bytes)
{
    std::ofstream file{path, std::ios::binary | std::ios::app};
    file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

} // namespace

TEST_CLASS(LogTests)
{
public:
    TEST_METHOD(FindsTheLevelBeforeTheMessage)
    {
        AssertLevel(LogLevel::Error,
                    {"ERROR", "ERROR: no", "error: no", "2026-12-28 12:00:03,120 ERROR [main] Failed",
                     "[12:00:01] [Server thread/ERROR]: no", "[Error] no",
                     "12:00:00.123 [main] FATAL a.B - no", "2026-12-28T12:00:00Z ERROR no",
                     "12:00:00 worker-1 ERROR no", "12:00:00 | ERROR | no", "[12:00:00 ERR] no", "SEVERE: no",
                     "12:00:00 main ERROR no"});
        AssertLevel(LogLevel::Warning,
                    {"[12:00:02] [Server thread/WARN]: slow", "Warning: slow", "<warn> slow",
                     "2026-12-23 09:31:50.605 WARN  [6896] [Startup] slow"});
        AssertLevel(LogLevel::Info, {"[main/INFO] [mod]: error while reading", "INFO  started",
                                     "2026/12/28 12:00:00 INFO no ERROR here"});
        AssertLevel(LogLevel::Debug, {"[Worker-1/DEBUG]: x", "TRACE x", "[12:00:00] (debug) x"});
    }

    TEST_METHOD(FindsTheLevelInFields)
    {
        AssertLevel(LogLevel::Error, {R"({"time":"12:00","level":"error","msg":"no"})",
                                      R"(time=12:00 level=error msg="no")", R"({"severity": "CRITICAL"})"});
        AssertLevel(LogLevel::None, {"the water level: errors", "sublevel=error", "level", "level="});
    }

    TEST_METHOD(AWordInASentenceIsNoLevel)
    {
        AssertLevel(LogLevel::None,
                    {"No error in this line", "An ERROR occurred", "12:00:00 There was an ERROR in it",
                     "errors: 0", "Error handling is fine", "informational", "[unclosed ERROR", "Warnings",
                     "", "[Error handling]", "12:00:00 http://x/ and ERROR"});
    }

    TEST_METHOD(AStackTraceBelongsToTheLineAbove)
    {
        const std::array lines{"java.lang.IllegalStateException: no", "\tat a.B.c(B.java:10)",
                               "Caused by: java.io.IOException: x", "\t... 3 more"};
        for (const LogLevel above : {LogLevel::Error, LogLevel::Warning})
        {
            LogLevel level = above;
            for (const char* line : lines)
            {
                level = LevelOf(line, level);
                Assert::IsTrue(level == above);
            }
        }
        Assert::IsTrue(LevelOf("java.lang.Error", LogLevel::Info) == LogLevel::Error);
        Assert::IsTrue(LevelOf("Exception in thread \"main\" a.B", LogLevel::None) == LogLevel::Error);
        Assert::IsTrue(LevelOf("Next message", LogLevel::Error) == LogLevel::None);
        Assert::IsTrue(LevelOf("\r\n", LogLevel::Error) == LogLevel::None);
    }

    TEST_METHOD(KnowsWhereTheLevelEnds)
    {
        Assert::IsTrue(ClassifyLogLine("12:00 INFO x", {}) == LogLine{LogLevel::Info, 10});
        Assert::IsTrue(ClassifyLogLine("[a/INFO]: x", {}) == LogLine{LogLevel::Info, 8});
        Assert::IsTrue(ClassifyLogLine("  at x", LogLevel::Error) == LogLine{LogLevel::Error, 0});
    }

    TEST_METHOD(FollowsWhatIsAdded)
    {
        const TestFolder folder;
        const auto path = folder.Path() / L"a.log";
        Put(path, "one\r\n");
        Reader reader{path};
        reader.Expect("one\r\n");
        Append(path, "two\nthree\n");
        reader.Expect("one\r\ntwo\nthree\n");
    }

    TEST_METHOD(ShowsLinesAndCharactersOnlyCompletely)
    {
        const TestFolder folder;
        const auto path = folder.Path() / L"a.log";
        Put(path, "one\nh\xC3");
        Reader reader{path};
        reader.Expect("one\n");
        Append(path, "\xA4lf\n");
        reader.Expect("one\nh\xC3\xA4lf\n");
        // The last line of a program that has ended.
        Append(path, "end\xC3");
        reader.Expect("one\nh\xC3\xA4lf\nend");
        Append(path, "\xA4\n");
        reader.Expect("one\nh\xC3\xA4lf\nend\xC3\xA4\n");
    }

    TEST_METHOD(StartsOverWhenTheFileIsEmptiedOrReplaced)
    {
        const TestFolder folder;
        const auto path = folder.Path() / L"a.log";
        Put(path, "one\ntwo\n");
        Reader reader{path};
        reader.Expect("one\ntwo\n");
        Put(path, "");
        reader.Expect("");
        Append(path, "new\n");
        reader.Expect("new\n");
        // Longer than before, so that only the content tells.
        std::filesystem::rename(path, folder.Path() / L"a.1.log");
        Put(path, "another file\nwith more\n");
        reader.Expect("another file\nwith more\n");
    }

    TEST_METHOD(ReportsAMissingFileOnceAndGoesOn)
    {
        const TestFolder folder;
        const auto path = folder.Path() / L"a.log";
        Reader reader{path};
        for (int round = 0; round < 40 && reader.errors == 0; ++round)
        {
            std::this_thread::sleep_for(20ms);
            reader.Take();
        }
        std::this_thread::sleep_for(100ms);
        reader.Take();
        Assert::AreEqual(1, reader.errors);
        Put(path, "back\n");
        reader.Expect("back\n");
    }

    TEST_METHOD(UnderstandsOtherEncodings)
    {
        const TestFolder folder;
        const auto wide = folder.Path() / L"wide.log";
        Put(wide, std::string_view{"\xFF\xFE"
                                   "a\0\n\0\x0A\x01",
                                   8});
        Reader reader{wide};
        reader.Expect("a\n");
        Assert::AreEqual(TextEncoding::Utf16LittleEndian, reader.encoding.codePage);
        // The first half of a line feed is no line feed.
        Append(wide, std::string_view{"\n\0", 2});
        reader.Expect("a\n\xC4\x8A\n");

        const auto mixed = folder.Path() / L"mixed.log";
        Put(mixed, "\xC3\xA4\n");
        Reader second{mixed};
        second.Expect("\xC3\xA4\n");
        Append(mixed, "\xE4\n");
        second.Expect("\xC3\xA4\n\xC3\xA4\n");
    }

    TEST_METHOD(ReadsLongFilesInPieces)
    {
        const TestFolder folder;
        const auto path = folder.Path() / L"a.log";
        // More than two pieces, the second one without any line feed.
        std::string text = "start\n" + std::string(17 * 1024 * 1024, 'x') + "\nend\n";
        Put(path, text);
        LogFollower follower{[](const std::wstring&) {}, [] { Assert::Fail(L"Unexpected error"); }, 10ms};
        follower.Follow(path.wstring(), TextEncoding::Western);
        std::string read;
        for (int round = 0; round < 500 && read.size() < text.size(); ++round)
        {
            std::this_thread::sleep_for(10ms);
            read += follower.Take(path.wstring()).text;
        }
        // Without writing the text to the report.
        Assert::IsTrue(read == text);
    }
};

} // namespace tystie::tests

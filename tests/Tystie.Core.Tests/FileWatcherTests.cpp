#include <condition_variable>
#include <fstream>
#include <vector>

#include <Windows.h>
#include <CppUnitTest.h>

#include "Documents/FileWatcher.h"
#include "TestFolder.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace std::chrono_literals;

namespace tystie::tests
{

namespace
{

// Collects what a watcher reports.
class Reports
{
public:
    void Add(const std::optional<slipway::FileStamp>& stamp)
    {
        const std::scoped_lock lock{m_mutex};
        m_stamps.push_back(stamp);
        m_arrived.notify_all();
    }

    [[nodiscard]] std::vector<std::optional<slipway::FileStamp>> WaitFor(size_t count)
    {
        std::unique_lock lock{m_mutex};
        m_arrived.wait_for(lock, 5s, [&] { return m_stamps.size() >= count; });
        return m_stamps;
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_arrived;
    std::vector<std::optional<slipway::FileStamp>> m_stamps;
};

void Put(const std::filesystem::path& path, std::string_view text)
{
    std::ofstream{path, std::ios::binary} << text;
}

} // namespace

TEST_CLASS(FileWatcherTests)
{
public:
    TEST_METHOD(ReportsEveryChangeOnce)
    {
        const TestFolder folder;
        const auto path = folder.Path() / L"file.txt";
        Put(path, "one");
        Reports reports;
        FileWatcher watcher{[&](const std::wstring&, const auto& stamp) { reports.Add(stamp); },
                            [] { Assert::Fail(L"Unexpected error"); }, 10ms};
        watcher.Watch(path, slipway::StampOf(path.wstring()).Value());

        Put(path, "changed");
        Assert::AreEqual(uint64_t{7}, reports.WaitFor(1).at(0)->size);

        std::filesystem::remove(path);
        Assert::IsFalse(reports.WaitFor(2).at(1).has_value());

        Put(path, "back");
        Assert::AreEqual(uint64_t{4}, reports.WaitFor(3).at(2)->size);
        Assert::AreEqual(size_t{3}, reports.WaitFor(3).size());
    }

    TEST_METHOD(IgnoresItsOwnProgram)
    {
        const TestFolder folder;
        const auto own = folder.Path() / L"own.txt";
        const auto closed = folder.Path() / L"closed.txt";
        const auto other = folder.Path() / L"other.txt";
        for (const auto& path : {own, closed, other})
        {
            Put(path, "one");
        }
        Reports reports;
        // Checks only when asked to.
        FileWatcher watcher{[&](const std::wstring&, const auto& stamp) { reports.Add(stamp); },
                            [] { Assert::Fail(L"Unexpected error"); }, 1h};
        for (const auto& path : {own, closed, other})
        {
            watcher.Watch(path, slipway::StampOf(path.wstring()).Value());
            Put(path, "changed!");
        }
        watcher.Watch(own, slipway::StampOf(own.wstring()).Value());
        watcher.Forget(closed);
        Put(other, "changed");
        watcher.CheckNow();
        const auto stamps = reports.WaitFor(1);
        Assert::AreEqual(size_t{1}, stamps.size());
        Assert::AreEqual(uint64_t{7}, stamps.at(0)->size);
    }
};

} // namespace tystie::tests

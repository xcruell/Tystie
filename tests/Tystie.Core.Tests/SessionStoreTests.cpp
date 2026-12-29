#include <algorithm>

#include <Windows.h>
#include <CppUnitTest.h>
#include <wil/resource.h>

#include "Session/SessionStore.h"
#include "TestFolder.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace std::string_literals;

namespace tystie::tests
{

namespace
{

SessionTab Unsaved(const SessionStore& store, const std::string& text, std::wstring name)
{
    SessionTab tab;
    tab.name = std::move(name);
    tab.backup = store.KeepText(text).Value();
    return tab;
}

size_t CountTexts(const std::filesystem::path& folder)
{
    return static_cast<size_t>(
        std::ranges::count_if(std::filesystem::directory_iterator{folder},
                              [](const auto& entry) { return entry.path().extension() == L".txt"; }));
}

} // namespace

TEST_CLASS(SessionStoreTests)
{
public:
    TEST_METHOD(BringsBackTabsAndTexts)
    {
        const TestFolder folder;
        const SessionStore store{folder.Path() / L"session"};
        const std::string text = "\xEF\xBB\xBF\0gr\xC3\xBC\xC3\x9F\r\n\n"s;
        SessionTab changed = Unsaved(store, text, L"Größe.txt");
        changed.path = L"C:\\Ordner\\Größe.txt";
        changed.encoding = {TextEncoding::Utf16BigEndian, true};
        changed.lineEnding = LineEnding::Unix;
        changed.stamp = slipway::FileStamp{UINT64_MAX, INT64_MAX - 1};
        changed.place = {7, 2, 1};
        changed.language = L"cpp";
        SessionTab unchanged;
        unchanged.path = L"C:\\b.txt";
        unchanged.name = L"b.txt";
        Assert::IsFalse(store.SaveTabs({{changed, unchanged}, 1, {}}).has_value());

        const RestoredSession restored = store.Load().Value();
        Assert::AreEqual(size_t{2}, restored.tabs.size());
        Assert::AreEqual(size_t{1}, restored.active);
        Assert::IsTrue(restored.tabs[0].tab == changed);
        Assert::IsTrue(restored.tabs[0].text == text);
        Assert::IsTrue(restored.tabs[1].tab == unchanged);
        Assert::IsFalse(restored.tabs[1].text.has_value());
        Assert::IsTrue(restored.damaged.empty());
    }

    TEST_METHOD(BringsBackGroups)
    {
        const TestFolder folder;
        const SessionStore store{folder.Path() / L"session"};
        SessionTab grouped;
        grouped.path = L"C:\\a.txt";
        grouped.look = {.color = 0xF2793A, .symbol = L"star", .image = {}};
        grouped.group = 3;
        SessionTab lost;
        lost.path = L"C:\\b.txt";
        lost.group = 4;
        const slipway::TabGroup group{
            .number = 3, .name = L"Notizen", .look = {.symbol = L"code"}, .isCollapsed = true};
        Assert::IsFalse(store.SaveTabs({{grouped, lost}, 0, {group}}).has_value());

        const RestoredSession restored = store.Load().Value();
        Assert::IsTrue(restored.groups == std::vector{group});
        Assert::IsTrue(restored.tabs[0].tab == grouped);
        // Its group does not exist.
        Assert::AreEqual(slipway::TabGroup::None, restored.tabs[1].tab.group);
    }

    TEST_METHOD(StartsWithoutAnything)
    {
        const TestFolder folder;
        Assert::IsTrue(SessionStore{folder.Path() / L"missing"}.Load().Value().tabs.empty());
    }

    TEST_METHOD(ForgetsWhatNoTabNeeds)
    {
        const TestFolder folder;
        const SessionStore store{folder.Path()};
        const SessionTab first = Unsaved(store, "first", L"1");
        const SessionTab second = Unsaved(store, "second", L"2");
        Assert::IsFalse(store.SaveTabs({{first, second}, 0}).has_value());
        Assert::AreEqual(size_t{2}, CountTexts(folder.Path()));
        Assert::IsFalse(store.SaveTabs({{second}, 0}).has_value());
        Assert::AreEqual(size_t{1}, CountTexts(folder.Path()));
        Assert::IsTrue(store.Load().Value().tabs[0].text == "second"s);
    }

    TEST_METHOD(KeepsTheOldListUntilTheNewOneIsThere)
    {
        const TestFolder folder;
        const SessionStore store{folder.Path()};
        Assert::IsFalse(store.SaveTabs({{Unsaved(store, "old", L"1")}, 0}).has_value());
        // As after a crash between the two steps.
        static_cast<void>(store.KeepText("new").Value());
        const RestoredSession restored = store.Load().Value();
        Assert::AreEqual(size_t{1}, restored.tabs.size());
        Assert::IsTrue(restored.tabs[0].text == "old"s);
    }

    TEST_METHOD(ReportsADamagedTextAndKeepsTheOthers)
    {
        const TestFolder folder;
        const SessionStore store{folder.Path()};
        SessionTab withFile = Unsaved(store, "with a file", L"1");
        withFile.path = L"C:\\a.txt";
        const SessionTab gone = Unsaved(store, "broken", L"2");
        const SessionTab fine = Unsaved(store, "fine", L"3");
        Assert::IsFalse(store.SaveTabs({{withFile, gone, fine}, 0}).has_value());
        Put(folder.Path() / withFile.backup, "with a");
        Put(folder.Path() / gone.backup, "brokem");

        const RestoredSession restored = store.Load().Value();
        Assert::AreEqual(size_t{2}, restored.tabs.size());
        // What is in the file can still be opened.
        Assert::IsFalse(restored.tabs[0].text.has_value());
        Assert::IsTrue(restored.tabs[1].text == "fine"s);
        Assert::AreEqual(size_t{2}, restored.damaged.size());
        Assert::AreEqual("brokem"s, Get(restored.damaged[1]));
        // Nor do they disappear later.
        Assert::IsFalse(store.SaveTabs({}).has_value());
        Assert::AreEqual("brokem"s, Get(restored.damaged[1]));
    }

    TEST_METHOD(FindsTheTextsWithoutAList)
    {
        const TestFolder folder;
        const SessionStore store{folder.Path()};
        const SessionTab first = Unsaved(store, "first\n", L"1");
        const SessionTab second = Unsaved(store, "second", L"2");
        Assert::IsFalse(store.SaveTabs({{first, second}, 0}).has_value());
        Put(folder.Path() / L"tabs.json", "{\"tabs\": [");

        const RestoredSession restored = store.Load().Value();
        Assert::AreEqual(size_t{2}, restored.tabs.size());
        Assert::AreEqual(size_t{1}, restored.damaged.size());
        Assert::AreEqual("{\"tabs\": ["s, Get(restored.damaged[0]));
    }

    TEST_METHOD(FailsInsteadOfForgettingWhatItCannotRead)
    {
        const TestFolder folder;
        const SessionStore store{folder.Path()};
        Assert::IsFalse(store.SaveTabs({{Unsaved(store, "text", L"1")}, 0}).has_value());
        const auto lock = [](const std::filesystem::path& path) {
            return wil::unique_hfile{CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING,
                                                 FILE_ATTRIBUTE_NORMAL, nullptr)};
        };
        {
            const wil::unique_hfile owner = lock(folder.Path() / store.KeepText("text").Value());
            Assert::IsTrue(slipway::FileErrorKind::InUse == store.Load().Error().kind);
        }
        const wil::unique_hfile owner = lock(folder.Path() / L"tabs.json");
        Assert::IsTrue(slipway::FileErrorKind::InUse == store.Load().Error().kind);
        Assert::IsTrue(store.SaveTabs({}).has_value());
        Assert::AreEqual(size_t{1}, CountTexts(folder.Path()));
    }

    TEST_METHOD(ReadsOnlyInItsOwnFolder)
    {
        const TestFolder folder;
        Put(folder.Path() / L"secret.txt", "secret");
        const SessionStore store{folder.Path() / L"session"};
        SessionTab tab;
        tab.backup = L"..\\secret.txt";
        Assert::IsFalse(store.SaveTabs({{tab}, 0}).has_value());
        Assert::IsTrue(store.Load().Value().tabs.empty());
        Assert::AreEqual("secret"s, Get(folder.Path() / L"secret.txt"));
    }
};

} // namespace tystie::tests

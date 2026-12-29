#include "Session/SessionStore.h"

#include <algorithm>
#include <charconv>
#include <format>
#include <set>

#include <wil/filesystem.h>
#include <wil/result.h>

#include "Documents/DocumentLoader.h"
#include "Slipway.Core/Operations/SafeFileWriter.h"
#include "Slipway.Core/Platform/Json.h"
#include "Slipway.Core/Platform/Sha256.h"
#include "Slipway.Core/Platform/Utf8.h"

namespace tystie
{

namespace
{

using slipway::FileError;
using slipway::FileErrorKind;

constexpr const wchar_t* ListName = L"tabs.json";
constexpr const wchar_t* TextEnding = L".txt";
constexpr const wchar_t* DamagedFolder = L"damaged";

constexpr std::pair<LineEnding, const wchar_t*> LineEndingNames[] = {
    {LineEnding::Windows, L"crlf"}, {LineEnding::Unix, L"lf"}, {LineEnding::ClassicMac, L"cr"}};

std::wstring NameFor(const std::string& text)
{
    slipway::Sha256 checksum;
    checksum.Add(text);
    return checksum.Finish() + TextEnding;
}

slipway::Result<FileBytes> ReadAll(const std::filesystem::path& path)
{
    return ReadFileBytes(path.wstring(), [](double) {}, {});
}

// The numbers of a stamp are too large for the numbers of JSON.
template <typename Number>
std::optional<Number> ReadLongNumber(ABI::Windows::Data::Json::IJsonObject* object, const wchar_t* name)
{
    const std::string text = slipway::ToUtf8(slipway::ReadText(object, name));
    Number number{};
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
    return error == std::errc{} && end == text.data() + text.size() ? std::optional{number} : std::nullopt;
}

size_t ReadPosition(ABI::Windows::Data::Json::IJsonObject* object, const wchar_t* name)
{
    const double number = slipway::ReadNumber(object, name).value_or(0);
    // The largest file fits as well.
    return number >= 0 && number <= static_cast<double>(LargestFile) * 4 ? static_cast<size_t>(number) : 0;
}

slipway::TabLook ReadLook(ABI::Windows::Data::Json::IJsonObject* object)
{
    return {.color = slipway::ReadColor(object, L"color"),
            .symbol = slipway::ReadText(object, L"symbol"),
            .image = slipway::ReadText(object, L"image")};
}

void WriteLook(ABI::Windows::Data::Json::IJsonObject* object, const slipway::TabLook& look)
{
    if (look.color)
    {
        slipway::WriteColor(object, L"color", *look.color);
    }
    slipway::WriteText(object, L"symbol", look.symbol);
    slipway::WriteText(object, L"image", look.image);
}

// None if the number makes no sense.
int ReadGroupNumber(ABI::Windows::Data::Json::IJsonObject* object, const wchar_t* name)
{
    constexpr double Highest = 1'000'000;
    const double number = slipway::ReadNumber(object, name).value_or(slipway::TabGroup::None);
    return number > 0 && number <= Highest ? static_cast<int>(number) : slipway::TabGroup::None;
}

void WriteGroup(ABI::Windows::Data::Json::IJsonObject* object, const slipway::TabGroup& group)
{
    slipway::WriteNumber(object, L"number", group.number);
    slipway::WriteText(object, L"name", group.name);
    slipway::WriteFlag(object, L"collapsed", group.isCollapsed);
    WriteLook(object, group.look);
}

std::vector<slipway::TabGroup> ReadGroups(ABI::Windows::Data::Json::IJsonObject* list)
{
    std::vector<slipway::TabGroup> groups;
    for (const slipway::JsonObject& entry : slipway::ReadObjects(list, L"groups"))
    {
        slipway::TabGroup group{.number = ReadGroupNumber(entry.get(), L"number"),
                                .name = slipway::ReadText(entry.get(), L"name"),
                                .look = ReadLook(entry.get()),
                                .isCollapsed = slipway::ReadFlag(entry.get(), L"collapsed").value_or(false)};
        if (group.number != slipway::TabGroup::None &&
            std::ranges::find(groups, group.number, &slipway::TabGroup::number) == groups.end())
        {
            groups.push_back(std::move(group));
        }
    }
    return groups;
}

SessionTab ReadTab(ABI::Windows::Data::Json::IJsonObject* object)
{
    SessionTab tab;
    tab.path = slipway::ReadText(object, L"path");
    tab.name = slipway::ReadText(object, L"name");
    tab.encoding.codePage =
        static_cast<unsigned>(slipway::ReadNumber(object, L"codePage").value_or(TextEncoding::Utf8));
    tab.encoding.hasByteOrderMark = slipway::ReadFlag(object, L"byteOrderMark").value_or(false);
    slipway::ReadChoice(object, L"lineEnding", LineEndingNames, tab.lineEnding);
    const auto size = ReadLongNumber<uint64_t>(object, L"fileSize");
    const auto lastWrite = ReadLongNumber<int64_t>(object, L"fileTime");
    if (size && lastWrite)
    {
        tab.stamp = slipway::FileStamp{*size, *lastWrite};
    }
    tab.place = {.caret = ReadPosition(object, L"caret"),
                 .anchor = ReadPosition(object, L"anchor"),
                 .firstLine = ReadPosition(object, L"firstLine")};
    tab.language = slipway::ReadText(object, L"language");
    tab.backup = slipway::ReadText(object, L"backup");
    tab.look = ReadLook(object);
    tab.group = ReadGroupNumber(object, L"group");
    return tab;
}

void WriteTab(ABI::Windows::Data::Json::IJsonObject* object, const SessionTab& tab)
{
    slipway::WriteText(object, L"path", tab.path);
    slipway::WriteText(object, L"name", tab.name);
    slipway::WriteNumber(object, L"codePage", tab.encoding.codePage);
    slipway::WriteFlag(object, L"byteOrderMark", tab.encoding.hasByteOrderMark);
    slipway::WriteChoice(object, L"lineEnding", LineEndingNames, tab.lineEnding);
    if (tab.stamp)
    {
        slipway::WriteText(object, L"fileSize", std::to_wstring(tab.stamp->size));
        slipway::WriteText(object, L"fileTime", std::to_wstring(tab.stamp->lastWrite));
    }
    slipway::WriteNumber(object, L"caret", static_cast<double>(tab.place.caret));
    slipway::WriteNumber(object, L"anchor", static_cast<double>(tab.place.anchor));
    slipway::WriteNumber(object, L"firstLine", static_cast<double>(tab.place.firstLine));
    slipway::WriteText(object, L"language", tab.language);
    slipway::WriteText(object, L"backup", tab.backup);
    WriteLook(object, tab.look);
    slipway::WriteNumber(object, L"group", tab.group);
}

} // namespace

SessionStore::SessionStore(std::filesystem::path folder) : m_folder{std::move(folder)} {}

std::vector<std::wstring> SessionStore::ListTexts() const
{
    std::vector<std::wstring> names;
    std::error_code failed;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator{m_folder, failed})
    {
        if (entry.path().extension() == TextEnding)
        {
            names.push_back(entry.path().filename().wstring());
        }
    }
    // Without a folder, nothing was ever kept.
    THROW_HR_IF(HRESULT_FROM_WIN32(static_cast<DWORD>(failed.value())),
                failed && failed != std::errc::no_such_file_or_directory);
    std::ranges::sort(names);
    return names;
}

std::wstring SessionStore::SetAside(const std::wstring& name) const
{
    const std::filesystem::path folder = m_folder / DamagedFolder;
    std::filesystem::create_directories(folder);
    SYSTEMTIME now{};
    GetLocalTime(&now);
    // A second damaged file must not replace the first one.
    const std::filesystem::path target =
        folder / std::format(L"{:04}-{:02}-{:02} {:02}-{:02}-{:02}-{:03} {}", now.wYear, now.wMonth, now.wDay,
                             now.wHour, now.wMinute, now.wSecond, now.wMilliseconds, name);
    THROW_IF_WIN32_BOOL_FALSE(MoveFileExW((m_folder / name).c_str(), target.c_str(), MOVEFILE_WRITE_THROUGH));
    return target.wstring();
}

std::optional<FileError> SessionStore::RestoreText(RestoredTab& restored,
                                                   std::vector<std::wstring>& damaged) const
{
    const std::wstring& name = restored.tab.backup;
    // Only names: the list must not lead anywhere else.
    if (std::filesystem::path{name}.filename() != name)
    {
        damaged.push_back(name);
        return std::nullopt;
    }
    slipway::Result<FileBytes> content = ReadAll(m_folder / name);
    if (!content.HasValue())
    {
        if (content.Error().kind != FileErrorKind::NotFound)
        {
            return content.Error();
        }
        damaged.push_back((m_folder / name).wstring());
        return std::nullopt;
    }
    if (NameFor(content.Value().bytes) != name)
    {
        damaged.push_back(SetAside(name));
        return std::nullopt;
    }
    restored.text = std::move(content).Value().bytes;
    return std::nullopt;
}

slipway::Result<RestoredSession> SessionStore::RestoreTextsOnly() const
{
    RestoredSession session;
    for (const std::wstring& name : ListTexts())
    {
        RestoredTab restored;
        restored.tab.backup = name;
        if (const auto error = RestoreText(restored, session.damaged))
        {
            return *error;
        }
        if (restored.text)
        {
            restored.tab.lineEnding =
                CountLineEndings(*restored.text).MostFrequent().value_or(LineEnding::Windows);
            session.tabs.push_back(std::move(restored));
        }
    }
    return session;
}

slipway::Result<RestoredSession> SessionStore::Load() const
{
    const slipway::Result<FileBytes> list = ReadAll(m_folder / ListName);
    if (!list.HasValue())
    {
        return list.Error().kind == FileErrorKind::NotFound ? RestoreTextsOnly()
                                                            : slipway::Result<RestoredSession>{list.Error()};
    }
    const slipway::JsonObject object = slipway::ParseJsonObject(list.Value().bytes);
    if (!object)
    {
        const std::wstring kept = SetAside(ListName);
        slipway::Result<RestoredSession> texts = RestoreTextsOnly();
        if (!texts.HasValue())
        {
            return texts;
        }
        RestoredSession session = std::move(texts).Value();
        session.damaged.push_back(kept);
        return session;
    }
    RestoredSession session;
    session.active = ReadPosition(object.get(), L"active");
    session.groups = ReadGroups(object.get());
    for (const slipway::JsonObject& entry : slipway::ReadObjects(object.get(), L"tabs"))
    {
        RestoredTab restored{ReadTab(entry.get()), std::nullopt};
        if (!restored.tab.backup.empty())
        {
            if (const auto error = RestoreText(restored, session.damaged))
            {
                return *error;
            }
        }
        if (std::ranges::find(session.groups, restored.tab.group, &slipway::TabGroup::number) ==
            session.groups.end())
        {
            restored.tab.group = slipway::TabGroup::None;
        }
        // Without its backup, a text that has never been saved is gone.
        if (restored.text || !restored.tab.path.empty())
        {
            session.tabs.push_back(std::move(restored));
        }
    }
    return session;
}

slipway::Result<std::wstring> SessionStore::KeepText(const std::string& text) const
{
    if (const HRESULT result = wil::CreateDirectoryDeepNoThrow(m_folder.c_str()); FAILED(result))
    {
        return FileError::FromHresult(result, m_folder.wstring());
    }
    std::wstring name = NameFor(text);
    const std::wstring path = (m_folder / name).wstring();
    const slipway::Result<slipway::FileStamp> existing = slipway::StampOf(path);
    // The same name means the same content.
    if (existing.HasValue() && existing.Value().size == text.size())
    {
        return name;
    }
    const auto written = slipway::WriteFileSafely(
        path, text, existing.HasValue() ? std::optional{existing.Value()} : std::nullopt);
    return written.HasValue() ? slipway::Result<std::wstring>{std::move(name)} : written.Error();
}

std::optional<FileError> SessionStore::SaveTabs(const Session& session) const
{
    if (const HRESULT result = wil::CreateDirectoryDeepNoThrow(m_folder.c_str()); FAILED(result))
    {
        return FileError::FromHresult(result, m_folder.wstring());
    }
    const slipway::JsonObject object = slipway::CreateJsonObject();
    slipway::WriteNumber(object.get(), L"active", static_cast<double>(session.active));
    slipway::WriteObjects(object.get(), L"tabs", session.tabs, WriteTab);
    slipway::WriteObjects(object.get(), L"groups", session.groups, WriteGroup);
    const std::wstring path = (m_folder / ListName).wstring();
    const slipway::Result<slipway::FileStamp> existing = slipway::StampOf(path);
    const auto written =
        slipway::WriteFileSafely(path, slipway::ToJson(object.get()),
                                 existing.HasValue() ? std::optional{existing.Value()} : std::nullopt);
    if (!written.HasValue())
    {
        return written.Error();
    }
    std::set<std::wstring> needed;
    for (const SessionTab& tab : session.tabs)
    {
        needed.insert(tab.backup);
    }
    for (const std::wstring& name : ListTexts())
    {
        if (!needed.contains(name) && !DeleteFileW((m_folder / name).c_str()))
        {
            // The text that the user did not want to keep is still there.
            return FileError::FromWin32(GetLastError(), (m_folder / name).wstring());
        }
    }
    return std::nullopt;
}

} // namespace tystie

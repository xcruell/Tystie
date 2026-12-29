#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "Documents/TextFormat.h"
#include "Slipway.Core/Domain/TabGroups.h"
#include "Slipway.Core/Platform/FileStamp.h"

namespace tystie
{

// What the user sees of a text. Positions count bytes of UTF-8, lines start with 0.
struct ViewPlace
{
    size_t caret{};
    // Where the selection begins. The same as caret if nothing is selected.
    size_t anchor{};
    size_t firstLine{};

    [[nodiscard]] bool operator==(const ViewPlace&) const = default;
};

struct SessionTab
{
    // Empty for a text that has never been saved.
    std::wstring path;
    std::wstring name;
    TextEncoding encoding;
    LineEnding lineEnding{LineEnding::Windows};
    // The state of the file that the text comes from.
    std::optional<slipway::FileStamp> stamp;
    ViewPlace place;
    // Chosen by the user. Empty if it is recognized.
    std::wstring language;
    // The file with the text in the folder of the session. Empty if everything is in the file of the user.
    std::wstring backup;
    slipway::TabLook look;
    int group{slipway::TabGroup::None};

    [[nodiscard]] bool operator==(const SessionTab&) const = default;
};

struct Session
{
    std::vector<SessionTab> tabs;
    size_t active{};
    std::vector<slipway::TabGroup> groups;

    [[nodiscard]] bool operator==(const Session&) const = default;
};

struct RestoredTab
{
    SessionTab tab;
    // Only with changes that are not saved.
    std::optional<std::string> text;
};

struct RestoredSession
{
    std::vector<RestoredTab> tabs;
    size_t active{};
    std::vector<slipway::TabGroup> groups;
    // Backups that cannot be used any more, at the place where they were kept.
    std::vector<std::wstring> damaged;
};

// Keeps the open tabs and texts that are not saved in a folder of the program, so that neither a crash nor
// closing the program takes them. The files of the user are never touched.
//
// Every text has a file that is named after its content. So it is noticed if the content is not what it was,
// and a list of tabs never refers to a text that has already been replaced.
class SessionStore
{
public:
    explicit SessionStore(std::filesystem::path folder);

    // Empty if there is none. If only the list of tabs is damaged, the texts still come back.
    [[nodiscard]] slipway::Result<RestoredSession> Load() const;

    // Returns the name for SessionTab::backup.
    [[nodiscard]] slipway::Result<std::wstring> KeepText(const std::string& text) const;
    // The texts of all tabs have to be there already. Removes those that no tab needs any more.
    [[nodiscard]] std::optional<slipway::FileError> SaveTabs(const Session& session) const;

private:
    [[nodiscard]] slipway::Result<RestoredSession> RestoreTextsOnly() const;
    // Returns the error if the backup may be fine but cannot be read now.
    [[nodiscard]] std::optional<slipway::FileError> RestoreText(RestoredTab& restored,
                                                                std::vector<std::wstring>& damaged) const;
    // Returns where the file is now.
    [[nodiscard]] std::wstring SetAside(const std::wstring& name) const;
    [[nodiscard]] std::vector<std::wstring> ListTexts() const;

    std::filesystem::path m_folder;
};

} // namespace tystie

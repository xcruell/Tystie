#pragma once

#include "ProgramVersion.h"
#include "Slipway.Core/Platform/ProgramFolders.h"
#include "Slipway.Core/Settings/SettingsFile.h"
#include "Slipway/Composition/UserSettings.h"

namespace tystie
{

// The only place with the name of the program.
inline constexpr slipway::ProgramIdentity Identity{L"Tystie", L"xcruell/Tystie"};

inline constexpr const wchar_t* Version = L"" TYSTIE_VERSION_TEXT;

// What the user can switch on and off in the editor. The same for all tabs.
struct ViewSettings
{
    bool showsLineNumbers{true};
    bool folds{true};
    bool matchesBraces{true};
    // As dots and arrows.
    bool showsWhitespace{};
    // Lines that connect what is indented equally.
    bool showsIndentation{};
    // Long lines go on below, without a number of their own.
    bool wraps{true};
    bool showsColors{true};
    // Beside a Markdown text.
    bool showsPreview{};
    // The preview takes the place of the text.
    bool hidesTextBesidePreview{};
    // Pictures of a preview from the internet. Each tells its server that somebody looks at it.
    bool loadsPictures{};
    // Beside the code in a preview.
    bool showsCopyButtons{true};
    // Ctrl and a click on a task in a preview change the text.
    bool ticksTasks{true};
    // The limits of Scintilla.
    static constexpr int LeastZoom = -10;
    static constexpr int MostZoom = 60;
    // In points, on top of the standard size.
    int zoom{};
};

// Instead of the language that would be recognized for a file.
struct ChosenLanguage
{
    std::wstring path;
    // See LanguageDefinition, or PlainText.
    std::wstring language;
};

struct Settings
{
    slipway::Settings shared;
    ViewSettings view;
    std::vector<ChosenLanguage> languages;
};

// Languages, colors and icons beside the program.
[[nodiscard]] std::filesystem::path AssetDirectory();

class SettingsStore
{
public:
    [[nodiscard]] slipway::Result<Settings> Load() const;
    [[nodiscard]] std::optional<slipway::FileError> Save(const Settings& settings,
                                                         const Settings* previous) const;

private:
    slipway::SettingsFile m_file{slipway::SettingsFilePath(Identity), Identity};
};

using UserSettings = slipway::StoredSettings<SettingsStore, Settings>;

} // namespace tystie

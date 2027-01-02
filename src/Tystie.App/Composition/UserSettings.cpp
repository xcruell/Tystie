#include "pch.h"
#include "Composition/UserSettings.h"

namespace tystie
{

namespace
{

using ABI::Windows::Data::Json::IJsonObject;

constexpr std::pair<const wchar_t*, bool ViewSettings::*> ViewSwitches[] = {
    {L"showsLineNumbers", &ViewSettings::showsLineNumbers},
    {L"folds", &ViewSettings::folds},
    {L"matchesBraces", &ViewSettings::matchesBraces},
    {L"showsColors", &ViewSettings::showsColors},
    {L"showsWhitespace", &ViewSettings::showsWhitespace},
    {L"showsIndentation", &ViewSettings::showsIndentation},
    {L"showsPreview", &ViewSettings::showsPreview},
    {L"hidesTextBesidePreview", &ViewSettings::hidesTextBesidePreview},
    {L"loadsPictures", &ViewSettings::loadsPictures},
    {L"showsCopyButtons", &ViewSettings::showsCopyButtons},
    {L"ticksTasks", &ViewSettings::ticksTasks},
    {L"wrapsLines", &ViewSettings::wraps}};

void WriteView(IJsonObject* object, const ViewSettings& view)
{
    for (const auto& [name, value] : ViewSwitches)
    {
        slipway::WriteFlag(object, name, view.*value);
    }
    slipway::WriteNumber(object, L"zoom", view.zoom);
}

void ReadView(IJsonObject* object, ViewSettings& view)
{
    for (const auto& [name, value] : ViewSwitches)
    {
        view.*value = slipway::ReadFlag(object, name).value_or(view.*value);
    }
    view.zoom = static_cast<int>(std::clamp(slipway::ReadNumber(object, L"zoom").value_or(0),
                                            double{ViewSettings::LeastZoom}, double{ViewSettings::MostZoom}));
}

slipway::JsonObject CreateEntries(const Settings& settings)
{
    const slipway::JsonObject object = slipway::CreateJsonObject();
    slipway::WriteSettings(object.get(), settings.shared);
    WriteView(object.get(), settings.view);
    slipway::WriteObjects(object.get(), L"languages", settings.languages,
                          [](IJsonObject* entry, const ChosenLanguage& chosen) {
                              slipway::WriteText(entry, L"path", chosen.path);
                              slipway::WriteText(entry, L"language", chosen.language);
                          });
    return object;
}

} // namespace

std::filesystem::path AssetDirectory()
{
    return slipway::ProgramDirectory() / L"assets";
}

slipway::Result<Settings> SettingsStore::Load() const
{
    const slipway::Result<slipway::JsonObject> object = m_file.Load();
    if (!object.HasValue())
    {
        return object.Error();
    }
    Settings settings;
    settings.shared.isFirstStart = !object.Value();
    if (object.Value())
    {
        slipway::ReadSettings(object.Value().get(), settings.shared);
        ReadView(object.Value().get(), settings.view);
        for (const slipway::JsonObject& entry : slipway::ReadObjects(object.Value().get(), L"languages"))
        {
            settings.languages.push_back(
                {slipway::ReadText(entry.get(), L"path"), slipway::ReadText(entry.get(), L"language")});
        }
    }
    return settings;
}

std::optional<slipway::FileError> SettingsStore::Save(const Settings& settings,
                                                      const Settings* previous) const
{
    return m_file.Save(CreateEntries(settings), previous ? CreateEntries(*previous) : nullptr,
                       slipway::OptionalSettingNames());
}

} // namespace tystie

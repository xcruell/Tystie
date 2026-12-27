#include "pch.h"
#include "Composition/Services.h"

namespace tystie
{

namespace
{

slipway::JsonObject CreateEntries(const Settings& settings)
{
    const slipway::JsonObject object = slipway::CreateJsonObject();
    slipway::WriteSettings(object.get(), settings.shared);
    return object;
}

} // namespace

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

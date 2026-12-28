#include "Languages/AssetFile.h"

#include <wil/result.h>

#include "Documents/DocumentLoader.h"

namespace tystie
{

slipway::JsonObject ReadAsset(const std::filesystem::path& file)
{
    const auto content = ReadFileBytes(file.wstring(), [](double) {}, {});
    slipway::JsonObject object =
        content.HasValue() ? slipway::ParseJsonObject(content.Value().bytes) : slipway::JsonObject{};
    THROW_HR_IF_MSG(HRESULT_FROM_WIN32(ERROR_FILE_CORRUPT), !object, "%ls is missing or damaged",
                    file.c_str());
    return object;
}

} // namespace tystie

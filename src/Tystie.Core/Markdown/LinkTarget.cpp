#include "Markdown/LinkTarget.h"

#include <algorithm>
#include <array>
#include <filesystem>

#include <Windows.h>
#include <shlwapi.h>
#include <wil/result.h>

#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Platform/LocalContent.h"

namespace tystie
{

namespace
{

bool IsSameText(std::wstring_view first, std::wstring_view second)
{
    return CompareStringOrdinal(first.data(), static_cast<int>(first.size()), second.data(),
                                static_cast<int>(second.size()), TRUE) == CSTR_EQUAL;
}

// Empty if there is none. A single letter is a drive.
std::wstring_view SchemeOf(std::wstring_view link)
{
    const size_t end = link.find_first_of(L":/\\?#");
    return end != link.npos && end > 1 && link[end] == L':' ? link.substr(0, end) : std::wstring_view{};
}

// Replaces what stands for one character, such as %20.
std::wstring Unescape(std::wstring_view text)
{
    std::wstring result{text};
    THROW_IF_FAILED(
        UrlUnescapeW(result.data(), nullptr, nullptr, URL_UNESCAPE_INPLACE | URL_UNESCAPE_AS_UTF8));
    result.resize(wcslen(result.c_str()));
    return result;
}

} // namespace

LinkTarget ReadLink(std::wstring_view link, const std::wstring& documentPath)
{
    using enum LinkTarget::Kind;
    constexpr std::array<std::wstring_view, 3> WebSchemes{L"https", L"http", L"mailto"};
    const LinkTarget other{Other, std::wstring{link}};
    if (const std::wstring_view scheme = SchemeOf(link); !scheme.empty())
    {
        const bool isWeb = std::ranges::any_of(
            WebSchemes, [scheme](std::wstring_view known) { return IsSameText(known, scheme); });
        return isWeb ? LinkTarget{Web, std::wstring{link}} : other;
    }
    if (link.starts_with(L"www."))
    {
        return {Web, L"https://" + std::wstring{link}};
    }
    if (link.starts_with(L'#'))
    {
        return {Heading, Unescape(link.substr(1))};
    }
    const std::wstring relative = Unescape(link.substr(0, link.find_first_of(L"?#")));
    if (relative.empty() || documentPath.empty())
    {
        return other;
    }
    const std::filesystem::path document{documentPath};
    const std::filesystem::path path =
        (document.parent_path() / relative).lexically_normal().make_preferred();
    // Another computer would learn about it, even if only a picture is shown. A colon also stands for a
    // hidden part of a file.
    const bool isAllowed = IsSameText(path.root_name().native(), document.root_name().native()) &&
                           path.relative_path().native().find(L':') == std::wstring::npos;
    return isAllowed ? LinkTarget{File, path.wstring()} : other;
}

std::optional<std::wstring> FindPicture(std::wstring_view source, const std::wstring& documentPath)
{
    constexpr std::array<std::wstring_view, 9> Extensions{L".png", L".jpg",  L".jpeg", L".gif", L".bmp",
                                                          L".ico", L".webp", L".svg",  L".tif"};
    // More than that is no illustration.
    constexpr uint64_t MostBytes = 64 * 1024 * 1024;
    LinkTarget target = ReadLink(source, documentPath);
    if (target.kind != LinkTarget::Kind::File)
    {
        return std::nullopt;
    }
    const std::wstring extension = std::filesystem::path{target.value}.extension().wstring();
    if (std::ranges::none_of(Extensions,
                             [&](std::wstring_view known) { return IsSameText(known, extension); }))
    {
        return std::nullopt;
    }
    WIN32_FILE_ATTRIBUTE_DATA found{};
    if (!GetFileAttributesExW(slipway::ToExtendedPath(target.value).c_str(), GetFileExInfoStandard, &found))
    {
        // The preview says that the picture is missing.
        return std::nullopt;
    }
    const uint64_t size = (static_cast<uint64_t>(found.nFileSizeHigh) << 32) | found.nFileSizeLow;
    const bool isShown = (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 &&
                         slipway::HasLocalContent(found.dwFileAttributes) && size <= MostBytes;
    return isShown ? std::optional{std::move(target.value)} : std::nullopt;
}

} // namespace tystie

#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace tystie
{

// Where a link in a Markdown document leads.
struct LinkTarget
{
    enum class Kind
    {
        // For the browser or the mail program.
        Web,
        // In the same document. See AnchorOf.
        Heading,
        // On the drive of the document. It may not exist.
        File,
        // Nothing that Tystie opens.
        Other,
    };

    Kind kind{};
    // The address, the anchor or the complete path.
    std::wstring value;

    [[nodiscard]] bool operator==(const LinkTarget&) const = default;
};

// link is what the document says. documentPath is empty for a text that is not saved.
[[nodiscard]] LinkTarget ReadLink(std::wstring_view link, const std::wstring& documentPath);

// The file of a picture that can be shown without asking anybody: it is on the drive of the document, and not
// only in a cloud.
[[nodiscard]] std::optional<std::wstring> FindPicture(std::wstring_view source,
                                                      const std::wstring& documentPath);

} // namespace tystie

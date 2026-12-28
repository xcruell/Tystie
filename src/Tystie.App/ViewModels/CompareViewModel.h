#pragma once

#include "Comparison/TextComparer.h"
#include "Slipway/Controls/Notices.h"
#include "ViewModels/Document.h"

namespace tystie
{

// Compares two texts in the background. The older one is on the left. Use it only on the UI thread.
class CompareViewModel
{
public:
    struct Source
    {
        std::wstring name;
        // UTF-8.
        std::shared_ptr<const std::string> text;
        // Null for plain text.
        const LanguageDefinition* language{};
    };

    CompareViewModel(slipway::Notices& notices, slipway::ErrorReporter& errors);
    CompareViewModel(const CompareViewModel&) = delete;
    CompareViewModel& operator=(const CompareViewModel&) = delete;

    void Connect(std::function<void()> changed);
    void Disconnect();

    [[nodiscard]] static Source SourceOf(const Document& document);
    void Compare(Source left, Source right);
    // Reads the file first. ready runs once that has worked. Without codePage, the encoding is recognized.
    winrt::fire_and_forget CompareWithFile(std::wstring path, std::wstring name,
                                           std::optional<unsigned> codePage, Source right,
                                           std::function<void()> ready);

    [[nodiscard]] const Source& Left() const noexcept;
    [[nodiscard]] const Source& Right() const noexcept;
    [[nodiscard]] const CompareOptions& Options() const noexcept;
    void Options(CompareOptions options);
    // Null while it is not finished.
    [[nodiscard]] const std::shared_ptr<const Comparison>& Result() const noexcept;

private:
    winrt::fire_and_forget CompareInBackground();

    slipway::Notices& m_notices;
    slipway::ErrorReporter& m_errors;
    std::function<void()> m_changed;
    Source m_left;
    Source m_right;
    CompareOptions m_options;
    std::stop_source m_stop;
    std::shared_ptr<const Comparison> m_result;
};

} // namespace tystie

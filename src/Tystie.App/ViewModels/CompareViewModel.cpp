#include "pch.h"
#include "ViewModels/CompareViewModel.h"

#include "Documents/DocumentLoader.h"
#include "Language/Texts.h"
#include "ViewModels/Attempt.h"

namespace tystie
{

CompareViewModel::CompareViewModel(slipway::Notices& notices, slipway::ErrorReporter& errors)
    : m_notices{notices}, m_errors{errors}, m_changed{[] {}}
{
}

void CompareViewModel::Connect(std::function<void()> changed)
{
    m_changed = std::move(changed);
}

void CompareViewModel::Disconnect()
{
    m_stop.request_stop();
    m_changed = [] {};
    m_result.reset();
    m_left = {};
    m_right = {};
}

CompareViewModel::Source CompareViewModel::SourceOf(const Document& document)
{
    return {document.name, std::make_shared<const std::string>(document.editor->Text()), document.language};
}

void CompareViewModel::Compare(Source left, Source right)
{
    m_left = std::move(left);
    m_right = std::move(right);
    CompareInBackground();
}

winrt::fire_and_forget CompareViewModel::CompareWithFile(std::wstring path, std::wstring name,
                                                         std::optional<unsigned> codePage, Source right,
                                                         std::function<void()> ready)
{
    try
    {
        const winrt::apartment_context uiThread;
        co_await winrt::resume_background();

        const auto outcome = Attempt([&] { return LoadDocument(path, codePage, [](double) {}, {}); });

        co_await uiThread;
        slipway::Result<LoadedDocument> result = outcome();
        if (!result.HasValue())
        {
            m_notices.Show(std::format(L"{} {}", CurrentTexts().notOpened(name), result.Error().Message()));
            co_return;
        }
        Compare({name, std::make_shared<const std::string>(std::move(result).Value().text), right.language},
                right);
        ready();
    }
    catch (...)
    {
        m_errors.ReportCurrentException(L"Comparing with a file");
    }
}

const CompareViewModel::Source& CompareViewModel::Left() const noexcept
{
    return m_left;
}

const CompareViewModel::Source& CompareViewModel::Right() const noexcept
{
    return m_right;
}

const CompareOptions& CompareViewModel::Options() const noexcept
{
    return m_options;
}

void CompareViewModel::Options(CompareOptions options)
{
    if (options != m_options)
    {
        m_options = options;
        CompareInBackground();
    }
}

const std::shared_ptr<const Comparison>& CompareViewModel::Result() const noexcept
{
    return m_result;
}

winrt::fire_and_forget CompareViewModel::CompareInBackground()
{
    try
    {
        m_stop.request_stop();
        m_stop = {};
        const std::stop_token stop = m_stop.get_token();
        const std::shared_ptr<const std::string> left = m_left.text;
        const std::shared_ptr<const std::string> right = m_right.text;
        const CompareOptions options = m_options;
        const winrt::apartment_context uiThread;
        co_await winrt::resume_background();

        const auto outcome = Attempt([&] { return CompareTexts(*left, *right, options, stop); });

        co_await uiThread;
        std::optional<Comparison> result = outcome();
        if (result && !stop.stop_requested())
        {
            m_result = std::make_shared<const Comparison>(std::move(*result));
            m_changed();
        }
    }
    catch (...)
    {
        m_errors.ReportCurrentException(L"Comparing texts");
    }
}

} // namespace tystie

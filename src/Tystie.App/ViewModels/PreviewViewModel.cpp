#include "pch.h"
#include "ViewModels/PreviewViewModel.h"

#include "Markdown/LinkTarget.h"
#include "ViewModels/Attempt.h"

namespace tystie
{

namespace
{

constexpr const wchar_t* ErrorContext = L"Preview";
constexpr std::chrono::milliseconds TypingPause{150};
// Every block becomes an element of the window. More of them need hundreds of megabytes.
constexpr size_t LargestText = 256 * 1024;

void FindPictures(const std::vector<MarkdownBlock>& blocks, PreviewViewModel::Preview& preview)
{
    for (const MarkdownBlock& block : blocks)
    {
        for (const MarkdownSpan& span : block.spans)
        {
            if (span.kind == MarkdownSpan::Kind::Picture)
            {
                if (std::optional<std::wstring> file = FindPicture(span.source, preview.documentPath))
                {
                    preview.pictures.emplace(span.source, std::move(*file));
                }
            }
        }
        FindPictures(block.children, preview);
    }
}

PreviewViewModel::Preview Read(std::string_view text, std::wstring path)
{
    PreviewViewModel::Preview preview{.documentPath = std::move(path)};
    preview.isTooLarge = text.size() > LargestText;
    if (!preview.isTooLarge)
    {
        preview.blocks = ParseMarkdown(text);
        FindPictures(preview.blocks, preview);
    }
    return preview;
}

} // namespace

PreviewViewModel::PreviewViewModel(DocumentsViewModel& documents, UserSettings& settings,
                                   slipway::ErrorReporter& errors)
    : m_documents{documents}, m_settings{settings}, m_errors{errors},
      m_timer{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread().CreateTimer()},
      m_changed{[] {}}
{
    m_timer.Interval(TypingPause);
    m_timer.IsRepeating(false);
    m_timer.Tick([this](auto&&, auto&&) { ReadInBackground(true); });
}

void PreviewViewModel::Connect(std::function<void()> changed)
{
    m_changed = std::move(changed);
}

void PreviewViewModel::Disconnect()
{
    m_timer.Stop();
    m_changed = [] {};
    m_requested = {};
}

bool PreviewViewModel::IsAvailable() const
{
    const LanguageDefinition* language = m_documents.Active().language;
    return language && language->id == L"markdown";
}

PreviewPlace PreviewViewModel::Place() const
{
    const ViewSettings& view = m_settings.Current().view;
    return !view.showsPreview || !IsAvailable() ? PreviewPlace::Hidden
           : view.hidesTextBesidePreview        ? PreviewPlace::Alone
                                                : PreviewPlace::Beside;
}

void PreviewViewModel::Show(PreviewPlace place)
{
    m_settings.Change([place](Settings& settings) {
        settings.view.showsPreview = place != PreviewPlace::Hidden;
        settings.view.hidesTextBesidePreview = place == PreviewPlace::Alone;
    });
}

void PreviewViewModel::Toggle()
{
    m_settings.Change([](Settings& settings) { settings.view.showsPreview = !settings.view.showsPreview; });
}

void PreviewViewModel::Check()
{
    if (Place() == PreviewPlace::Hidden)
    {
        m_requested = {};
        m_result.reset();
        return;
    }
    const Document& document = m_documents.Active();
    State state{document.editor.get(), document.editor->Version(), document.path,
                m_settings.Current().view.loadsPictures};
    if (state == m_requested)
    {
        return;
    }
    const bool isTyping = state.editor == m_requested.editor;
    m_requested = std::move(state);
    m_timer.Stop();
    if (isTyping)
    {
        m_timer.Start();
    }
    else
    {
        ReadInBackground(false);
    }
}

const std::shared_ptr<const PreviewViewModel::Preview>& PreviewViewModel::Result() const noexcept
{
    return m_result;
}

winrt::fire_and_forget PreviewViewModel::ReadInBackground(bool isWhileTyping)
{
    try
    {
        const State state = m_requested;
        const Document& document = m_documents.Active();
        if (document.editor.get() != state.editor)
        {
            co_return;
        }
        const std::string text = document.editor->Text();
        const winrt::apartment_context uiThread;
        co_await winrt::resume_background();

        const auto outcome = Attempt([&] { return Read(text, state.path); });

        co_await uiThread;
        Preview preview = outcome();
        preview.loadsPictures = state.loadsPictures;
        preview.isWhileTyping = isWhileTyping;
        // Otherwise a newer one is on its way.
        if (state == m_requested)
        {
            m_result = std::make_shared<const Preview>(std::move(preview));
            m_changed();
        }
    }
    catch (...)
    {
        m_errors.ReportCurrentException(ErrorContext);
    }
}

} // namespace tystie

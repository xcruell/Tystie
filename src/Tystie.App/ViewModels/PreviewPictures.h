#pragma once

#include "Composition/UserSettings.h"
#include "Markdown/PictureContent.h"
#include "Slipway/Composition/ErrorReporter.h"

namespace tystie
{

// Loads drawings and pictures from the internet for the preview, a few at the same time. Use it only on the
// UI thread.
class PreviewPictures
{
public:
    // Null if the picture cannot be loaded.
    using Completion = std::function<void(std::shared_ptr<const PictureContent>)>;

    explicit PreviewPictures(slipway::ErrorReporter& errors);
    // Running downloads end soon, and nobody hears of them.
    ~PreviewPictures();
    PreviewPictures(const PreviewPictures&) = delete;
    PreviewPictures& operator=(const PreviewPictures&) = delete;

    // completed may run at once. Forgets it if isWanted returns false when it is its turn.
    void Load(const std::wstring& address, std::function<bool()> isWanted, Completion completed);
    // Never remembered, because a file may change.
    void LoadFile(const std::wstring& path, Completion completed);
    // The next ones start only after a moment without another call. While an address is being typed, its
    // first letters lead to other servers.
    void Hesitate();

private:
    struct Waiting
    {
        std::wstring address;
        std::function<bool()> isWanted;
        Completion completed;
    };
    struct Known
    {
        std::shared_ptr<const PictureContent> picture;
        std::chrono::steady_clock::time_point since;
    };

    void StartNext();
    winrt::fire_and_forget Download(std::wstring address);
    void Finish(const std::wstring& address, std::shared_ptr<const PictureContent> picture);
    [[nodiscard]] const Known* Find(const std::wstring& address);

    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_hesitation;
    std::vector<Waiting> m_waiting;
    std::set<std::wstring> m_running;
    std::map<std::wstring, Known> m_known;
    size_t m_knownBytes{};
    std::stop_source m_stop;
    // Coroutines check with it whether this object still exists. Only on the UI thread.
    std::shared_ptr<PreviewPictures*> m_self{std::make_shared<PreviewPictures*>(this)};
};

} // namespace tystie

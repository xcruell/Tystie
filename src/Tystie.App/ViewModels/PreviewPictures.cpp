#include "pch.h"
#include "ViewModels/PreviewPictures.h"

#include "ViewModels/Attempt.h"

namespace tystie
{

namespace
{

constexpr const wchar_t* ErrorContext = L"Picture in the preview";
constexpr size_t MostDownloads = 4;
constexpr size_t MostKnownBytes = 64 * 1024 * 1024;
constexpr std::chrono::milliseconds Hesitation{1000};
// The network may be back by then.
constexpr std::chrono::minutes FailureLasts{1};

using Outcome = std::shared_ptr<const PictureContent>;

// A missing or damaged picture is nothing unusual. The preview shows its placeholder then.
Outcome Share(slipway::Result<PictureContent> result)
{
    return result.HasValue() ? std::make_shared<const PictureContent>(std::move(result).Value()) : nullptr;
}

winrt::fire_and_forget ReadFileInBackground(std::wstring path, PreviewPictures::Completion completed,
                                            slipway::ErrorReporter& errors)
{
    try
    {
        const winrt::apartment_context uiThread;
        co_await winrt::resume_background();
        const auto outcome = Attempt([&] { return Share(ReadPictureFile(path)); });
        co_await uiThread;
        completed(outcome());
    }
    catch (...)
    {
        errors.ReportCurrentException(ErrorContext);
    }
}

} // namespace

PreviewPictures::PreviewPictures(slipway::ErrorReporter& errors)
    : m_errors{errors},
      m_hesitation{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread().CreateTimer()}
{
    m_hesitation.Interval(Hesitation);
    m_hesitation.IsRepeating(false);
    m_hesitation.Tick([this](auto&&, auto&&) { m_errors.Guard(ErrorContext, [this] { StartNext(); }); });
}

PreviewPictures::~PreviewPictures()
{
    m_hesitation.Stop();
    m_stop.request_stop();
}

void PreviewPictures::Load(const std::wstring& address, std::function<bool()> isWanted, Completion completed)
{
    if (const Known* known = Find(address))
    {
        completed(known->picture);
        return;
    }
    m_waiting.push_back({address, std::move(isWanted), std::move(completed)});
    if (!m_hesitation.IsRunning())
    {
        StartNext();
    }
}

void PreviewPictures::LoadFile(const std::wstring& path, Completion completed)
{
    ReadFileInBackground(path, std::move(completed), m_errors);
}

void PreviewPictures::Hesitate()
{
    m_hesitation.Stop();
    m_hesitation.Start();
}

const PreviewPictures::Known* PreviewPictures::Find(const std::wstring& address)
{
    const auto known = m_known.find(address);
    if (known == m_known.end())
    {
        return nullptr;
    }
    if (!known->second.picture && std::chrono::steady_clock::now() - known->second.since > FailureLasts)
    {
        m_known.erase(known);
        return nullptr;
    }
    return &known->second;
}

void PreviewPictures::StartNext()
{
    std::erase_if(m_waiting, [](const Waiting& waiting) { return !waiting.isWanted(); });
    for (const Waiting& waiting : m_waiting)
    {
        if (m_running.size() == MostDownloads)
        {
            return;
        }
        // The same picture may be in several places.
        if (m_running.insert(waiting.address).second)
        {
            Download(waiting.address);
        }
    }
}

winrt::fire_and_forget PreviewPictures::Download(std::wstring address)
{
    const std::weak_ptr weakSelf{m_self};
    slipway::ErrorReporter& errors = m_errors;
    try
    {
        const std::stop_token stop = m_stop.get_token();
        const winrt::apartment_context uiThread;
        co_await winrt::resume_background();
        const auto outcome = Attempt([&] { return Share(DownloadPicture(Identity, address, stop)); });
        co_await uiThread;
        if (const auto self = weakSelf.lock())
        {
            (*self)->m_running.erase(address);
            (*self)->Finish(address, outcome());
        }
    }
    catch (...)
    {
        errors.ReportCurrentException(ErrorContext);
    }
}

void PreviewPictures::Finish(const std::wstring& address, std::shared_ptr<const PictureContent> picture)
{
    const size_t size = picture ? picture->bytes.size() : 0;
    if (m_knownBytes + size > MostKnownBytes)
    {
        // Those on the screen stay there.
        m_known.clear();
        m_knownBytes = 0;
    }
    m_knownBytes += size;
    m_known.insert_or_assign(address, Known{picture, std::chrono::steady_clock::now()});
    std::vector<Completion> completed;
    std::erase_if(m_waiting, [&](Waiting& waiting) {
        const bool isDone = waiting.address == address;
        if (isDone)
        {
            completed.push_back(std::move(waiting.completed));
        }
        return isDone;
    });
    for (const Completion& complete : completed)
    {
        complete(picture);
    }
    if (!m_hesitation.IsRunning())
    {
        StartNext();
    }
}

} // namespace tystie

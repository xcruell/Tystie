#include "pch.h"
#include "App.xaml.h"

#include "Slipway/Composition/ProgramLanguage.h"
#include "Slipway/Updates/UpdateInstallation.h"

namespace winrt::Tystie::implementation
{

App::App()
{
    // XAML raises this for exceptions that escaped every boundary. The state of the program is then unknown,
    // so the error is reported and the program still ends.
    UnhandledException([this](auto&&, Microsoft::UI::Xaml::UnhandledExceptionEventArgs const& args) {
        if (m_services)
        {
            m_services->errors.Report(L"Unexpected error", args.Message());
        }
    });
}

void App::OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&)
{
    try
    {
        // Until the settings are read. If that fails, the message is at least in the language of Windows.
        slipway::ApplyLanguage({});
        const auto options = slipway::StartOptions::Parse(GetCommandLineW());
        // The new version that installs itself runs beside the old one.
        if (!options.installation)
        {
            m_instance.emplace(tystie::Identity.name);
        }
        const tystie::LaunchRequest request = options.BelongsToUpdate()
                                                  ? tystie::LaunchRequest{}
                                                  : tystie::LaunchRequest::Parse(GetCommandLineW());
        if (m_instance && m_instance->HandOver(request.ToMessage()))
        {
            Exit();
            return;
        }
        m_services = std::make_unique<tystie::Services>();
        slipway::ApplyLanguage(m_services->settings.Current().shared.language);
        if (slipway::ContinueUpdate(
                {tystie::Identity, m_services->internetThread, m_services->files, m_services->errors, {}},
                options, m_services->updates, [strong = get_strong()] { strong->Exit(); }))
        {
            return;
        }
        OpenWindow(std::nullopt);
        m_instance->Receive([this](std::vector<std::wstring> message) { Receive(std::move(message)); },
                            [this] { m_services->errors.ReportCurrentException(L"Another start"); });
        m_services->session.Restore();
        m_services->documents.Open(request);
        slipway::FileTypeRegistration{tystie::Identity, slipway::StartedProgram(tystie::Identity)}.Renew(
            m_services->OfferedFiles());
        m_services->logger.Write(
            slipway::LogLevel::Info, L"Startup",
            std::format(L"Tystie started on Windows build {}", m_services->platform.WindowsBuild()));
    }
    catch (...)
    {
        // Without services there is no log yet, but the user still has to learn why nothing appears.
        if (m_services)
        {
            m_services->errors.ReportCurrentException(L"Startup");
        }
        else
        {
            slipway::ErrorReporter::ShowMessage(tystie::Identity, L"Startup",
                                                slipway::DescribeCurrentException());
        }
        Exit();
    }
}

void App::OpenWindow(std::optional<MainWindow::Takeover> takeover)
{
    m_window = make_self<MainWindow>(
        *m_services, [strong = get_strong()] { strong->ChangeLanguage(); }, std::move(takeover));
    m_window->Activate();
}

void App::ChangeLanguage()
{
    m_services->languageChange.Apply([strong = get_strong()](std::function<void()> arrived) {
        const auto previous = strong->m_window;
        strong->OpenWindow(previous->HandOver(std::move(arrived)));
        return previous.as<Microsoft::UI::Xaml::Window>();
    });
}

void App::Receive(std::vector<std::wstring> message)
{
    const auto request = tystie::LaunchRequest::FromMessage(std::move(message));
    THROW_HR_IF(E_INVALIDARG, !request);
    m_window->ComeToFront();
    m_services->documents.Open(*request);
}

} // namespace winrt::Tystie::implementation

#pragma once

#include "Slipway/Controls/TabStrip.h"
#include "ViewModels/DocumentsViewModel.h"
#include "Views/TabLookDialog.h"

namespace tystie
{

// The tabs of all documents with their groups, and the menus for both.
class DocumentTabs
{
public:
    DocumentTabs(DocumentsViewModel& documents, TabLookServices services);
    DocumentTabs(const DocumentTabs&) = delete;
    DocumentTabs& operator=(const DocumentTabs&) = delete;

    [[nodiscard]] const winrt::Microsoft::UI::Xaml::Controls::Grid& Element() const noexcept;
    void Update();

private:
    using Owner = winrt::Microsoft::UI::Xaml::FrameworkElement;
    using Position = std::optional<winrt::Windows::Foundation::Point>;

    void ShowMenu(size_t tab, Owner const& owner, Position position);
    void ShowGroupMenu(size_t place, Owner const& owner, Position position);
    // For a group that the user has just made, or wants to change.
    void EditGroup(int number);

    DocumentsViewModel& m_documents;
    TabLookServices m_services;
    slipway::TabStrip m_strip;
};

} // namespace tystie

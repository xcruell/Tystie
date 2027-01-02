#include "pch.h"
#include "Views/DocumentTabs.h"

#include "Language/Texts.h"
#include "Platform/FileManager.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Controls/CommandMenu.h"
#include "Themes/Icons.h"

namespace tystie
{

namespace
{

slipway::Command CreateAction(const wchar_t* name, slipway::IconName icon, std::function<void()> execute)
{
    return {.name = name,
            .canExecute = [] { return true; },
            .execute = std::move(execute),
            .isChecked = [] { return false; },
            .icon = icon};
}

} // namespace

DocumentTabs::DocumentTabs(DocumentsViewModel& documents, TabLookServices services)
    : m_documents{documents}, m_services{services},
      m_strip{{.activate = [&documents](size_t tab) { documents.Activate(tab); },
               .close = [&documents](size_t tab) { documents.Close(tab); },
               .openNew = [&documents] { documents.AddNew(); },
               .move = [&documents](size_t tab, size_t place) { documents.Move(tab, place); },
               .moved = [&documents](size_t tab) { documents.SettleGroup(tab); },
               .showMenu = [this](size_t tab, Owner const& owner,
                                  Position position) { ShowMenu(tab, owner, position); },
               .toggleGroup =
                   [&documents](size_t place) {
                       slipway::TabGroup group = documents.Groups()[place];
                       group.isCollapsed = !group.isCollapsed;
                       documents.ChangeGroup(group);
                   },
               .showGroupMenu = [this](size_t place, Owner const& owner,
                                       Position position) { ShowGroupMenu(place, owner, position); }},
              services.icons,
              services.errors}
{
}

const winrt::Microsoft::UI::Xaml::Controls::Grid& DocumentTabs::Element() const noexcept
{
    return m_strip.Element();
}

void DocumentTabs::Update()
{
    const std::vector<slipway::TabGroup>& groups = m_documents.Groups();
    std::vector<slipway::TabHeader> tabs;
    for (const DocumentRef& document : m_documents.All().All())
    {
        const auto ownIcon = IconOf(document->look, m_services.images, m_services.icons);
        const auto group = std::ranges::find(groups, document->group, &slipway::TabGroup::number);
        tabs.push_back({.name = document->name,
                        .toolTip = document->path.empty() ? document->name : document->path,
                        .icon = ownIcon ? ownIcon : m_services.icons.Get(Icon::Text),
                        .state = document == m_documents.All().Active() ? slipway::TabState::Active
                                                                        : slipway::TabState::Inactive,
                        .hasUnsavedChanges = document->HasUnsavedChanges(),
                        .color = document->look.color,
                        .group = group == groups.end()
                                     ? std::nullopt
                                     : std::optional{static_cast<size_t>(group - groups.begin())}});
    }
    std::vector<slipway::TabGroupHeader> groupHeaders;
    for (const slipway::TabGroup& group : groups)
    {
        groupHeaders.push_back({.name = group.name,
                                .icon = IconOf(group.look, m_services.images, m_services.icons),
                                .color = group.look.color,
                                .isCollapsed = group.isCollapsed});
    }
    m_strip.Show(tabs, groupHeaders);
}

void DocumentTabs::ShowMenu(size_t tab, Owner const& owner, Position position)
{
    const Texts& texts = CurrentTexts();
    DocumentsViewModel& documents = m_documents;
    // The tabs may change while the menu is open.
    const DocumentRef document = documents.All().All()[tab];
    const auto run = [&documents, document](auto action) {
        return [&documents, document, action] {
            if (const auto place = documents.All().IndexOf(document))
            {
                action(documents, *place);
            }
        };
    };
    slipway::CommandMenu menu{m_services.icons, m_services.errors};
    menu.Add(CreateAction(texts.newGroup(), Icon::Add, run([this](DocumentsViewModel& all, size_t place) {
                              EditGroup(all.AddGroup(place, std::wstring{CurrentTexts().group()}));
                          })));
    std::vector<slipway::Command> targets;
    for (const slipway::TabGroup& group : documents.Groups())
    {
        targets.push_back({.name = group.name,
                           .canExecute = [] { return true; },
                           .execute = run([number = group.number](DocumentsViewModel& all, size_t place) {
                               // It may be gone by now.
                               if (std::ranges::find(all.Groups(), number, &slipway::TabGroup::number) !=
                                   all.Groups().end())
                               {
                                   all.MoveToGroup(place, number);
                               }
                           }),
                           .isChecked = [isOwn = group.number == document->group] { return isOwn; }});
    }
    if (!targets.empty())
    {
        menu.AddOptions(std::wstring{texts.moveToGroup()}, Icon::Files, {targets});
    }
    if (document->group != slipway::TabGroup::None)
    {
        menu.Add(
            CreateAction(texts.leaveGroup(), Icon::Discard, run([](DocumentsViewModel& all, size_t place) {
                             all.MoveToGroup(place, slipway::TabGroup::None);
                         })));
    }
    menu.Add(CreateAction(
        texts.tabLook(), Icon::Look, [this, run, document, weakOwner = winrt::make_weak(m_strip.Element())] {
            const auto window = weakOwner.get();
            if (!window)
            {
                return;
            }
            AskForTabLook(
                window, document->name, document->look,
                [run](const slipway::TabLook& look) {
                    run([&look](DocumentsViewModel& all, size_t place) { all.ChangeLook(place, look); })();
                },
                m_services);
        }));
    if (!document->path.empty())
    {
        const std::wstring name = texts.showIn(IsSkerryInstalled() ? L"Skerry" : L"Windows Explorer");
        menu.Add(CreateAction(name.c_str(), Icon::Folder,
                              [&errors = m_services.errors, name, path = document->path] {
                                  if (const auto error = ShowInFileManager(path))
                                  {
                                      errors.Report(name, error->Message());
                                  }
                              }));
    }
    menu.AddSeparator();
    menu.Add(CreateAction(slipway::CurrentTexts().closeTab(), Icon::CloseTab,
                          run([](DocumentsViewModel& all, size_t place) { all.Close(place); })));
    if (documents.All().HasSeveral())
    {
        menu.Add(CreateAction(texts.closeOthers(), Icon::CloseTab,
                              run([](DocumentsViewModel& all, size_t place) { all.CloseOthers(place); })));
    }
    menu.Show(owner, position);
}

void DocumentTabs::ShowGroupMenu(size_t place, Owner const& owner, Position position)
{
    const Texts& texts = CurrentTexts();
    DocumentsViewModel& documents = m_documents;
    const slipway::TabGroup group = documents.Groups()[place];
    slipway::CommandMenu menu{m_services.icons, m_services.errors};
    menu.Add(CreateAction(group.isCollapsed ? texts.expandGroup() : texts.collapseGroup(), Icon::Files,
                          [&documents, group] {
                              slipway::TabGroup changed = group;
                              changed.isCollapsed = !group.isCollapsed;
                              documents.ChangeGroup(changed);
                          }));
    menu.Add(
        CreateAction(texts.editGroup(), Icon::Edit, [this, number = group.number] { EditGroup(number); }));
    menu.AddSeparator();
    menu.Add(CreateAction(texts.dissolveGroup(), Icon::Discard,
                          [&documents, number = group.number] { documents.DissolveGroup(number); }));
    menu.Add(CreateAction(texts.closeGroup(), Icon::CloseTab,
                          [&documents, number = group.number] { documents.CloseGroup(number); }));
    menu.Show(owner, position);
}

void DocumentTabs::EditGroup(int number)
{
    const auto group = std::ranges::find(m_documents.Groups(), number, &slipway::TabGroup::number);
    if (group == m_documents.Groups().end())
    {
        return;
    }
    AskForTabGroup(
        m_strip.Element(), *group,
        [&documents = m_documents](const slipway::TabGroup& changed) { documents.ChangeGroup(changed); },
        m_services);
}

} // namespace tystie

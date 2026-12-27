#include "pch.h"
#include "Views/MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include "Language/Texts.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Controls/UnsavedChanges.h"
#include "Slipway/Settings/Welcome.h"
#include "Themes/Icons.h"
#include "Views/EmptyPage.h"

namespace winrt::Calloo::implementation
{

namespace Icon = calloo::Icon;
using namespace Microsoft::UI::Xaml;

MainWindow::MainWindow(calloo::Services& services, std::function<void()> changeLanguage,
                       std::optional<Takeover> takeover)
    : m_services{services}, m_changeLanguage{std::move(changeLanguage)}, m_takeover{std::move(takeover)}
{
}

void MainWindow::InitializeComponent()
{
    MainWindowT::InitializeComponent();
    ConnectWindow();
    ConnectSongs();
    AddCommands();
    AcceptFiles();
    slipway::WelcomeAtFirstStart(
        WindowSurface(), calloo::Identity.name, Icon::Calloo,
        {m_services.settings, m_services.themes, m_services.icons, m_services.dialogs, m_services.errors},
        m_changeLanguage);
    if (auto takeover = std::exchange(m_takeover, std::nullopt))
    {
        if (takeover->isShowingSettings)
        {
            ToggleSettings();
            m_settingsPage->OpenLanguage();
        }
        m_frame->TakePlace(takeover->place, std::move(takeover->arrived));
        return;
    }
    m_frame->Restore(m_services.settings.Current().shared.window);
}

void MainWindow::ConnectWindow()
{
    m_frame = std::make_unique<slipway::WindowFrame>(*this, WindowSurface(), TitleBarView(),
                                                     m_services.platform, m_services.errors);
    m_glass = make_self<slipway::DesktopGlass>(AppWindow(), m_frame->Backdrop(), DesktopLayer(),
                                               m_services.wallpaper, m_services.errors);
    m_services.themes.Connect(WindowSurface(), {DesktopLayer(), ImageLayer(), PaneSurface()}, m_glass);
    m_services.background->Connect(ImageLayer(), {.row = 1, .rows = 3});
    m_services.notices.Connect(WindowSurface());
    TitleBarView().Logo(m_services.icons.Get(Icon::Calloo));
    m_frame->AskBeforeClosing([weakSelf = get_weak()] {
        const auto self = weakSelf.get();
        return !self || self->MayClose();
    });
    WindowSurface().ActualThemeChanged(m_services.errors.Handler(
        get_weak(), L"Theme", [](MainWindow& self, auto&&, auto&&) { self.Paint(); }));
    Activated([weakSelf = get_weak()](auto&&, auto&&) {
        const auto self = weakSelf.get();
        if (!self)
        {
            return;
        }
        self->m_services.errors.Guard(L"Glass", [&] { self->m_glass->Refresh(); });
    });
    Closed([weakSelf = get_weak()](auto&&, auto&&) {
        if (const auto self = weakSelf.get())
        {
            self->Finish();
        }
    });
}

void MainWindow::ConnectSongs()
{
    calloo::PlaybackViewModel& playback = m_services.playback;
    const auto withSelf = [weakSelf = get_weak()](auto action) {
        return [weakSelf, action](auto&&... values) {
            if (const auto self = weakSelf.get())
            {
                action(*self, std::forward<decltype(values)>(values)...);
            }
        };
    };
    m_tabs = std::make_unique<slipway::TabStrip>(
        slipway::TabStrip::Actions{.activate = [&playback](size_t tab) { playback.Activate(tab); },
                                   .close =
                                       withSelf([](MainWindow& self, size_t tab) { self.CloseTab(tab); }),
                                   .openNew = withSelf([](MainWindow& self) { self.OpenFiles(); })},
        m_services.icons, m_services.errors);
    TitleBarView().Center(m_tabs->Element());
    m_transport = std::make_unique<calloo::TransportBar>(
        playback, m_services.settings, m_services.icons, m_services.errors,
        [this](const calloo::Part& part) { return m_stage->ColorOf(part); });
    m_stage = std::make_unique<calloo::StageView>(
        playback, m_services.settings, m_services.themes,
        withSelf([](MainWindow& self, int64_t time) { self.m_transport->ShowTime(time); }),
        m_services.errors);
    playback.Connect(withSelf([](MainWindow& self) { self.Update(); }), withSelf([](MainWindow& self) {
                         self.m_transport->ShowState();
                         self.m_stage->Refresh();
                     }));
    m_services.saver.Connect(withSelf([](MainWindow& self, const auto& song, auto chosen) {
                                 self.ChoosePath(song.path, std::move(chosen));
                             }),
                             withSelf([](MainWindow& self) { self.Update(); }));
    ConnectEditor();
    Paint();
    Update();
    m_transport->ShowState();
}

void MainWindow::ConnectEditor()
{
    m_roll = std::make_unique<calloo::PianoRollView>(
        m_services.editing, m_services.playback, m_services.settings, [this] { m_stage->Refresh(); },
        [this] { m_editBar->Update(); }, m_services.errors);
    m_editBar = std::make_unique<calloo::EditBar>(
        m_services.editing, m_services.icons, m_services.errors,
        calloo::EditBar::Actions{.brush = [this](std::optional<calloo::Hand> hand) { m_roll->Brush(hand); },
                                 .markedKeys = [this] { return m_roll->MarkedKeys(); },
                                 .redraw = [this] { m_stage->Refresh(); }});
    Controls::StackPanel bars;
    bars.Children().Append(m_editBar->Element());
    bars.Children().Append(m_transport->Element());
    m_editBar->Element().Visibility(Visibility::Collapsed);
    TransportHost().Child(bars);
}

void MainWindow::ShowEditor(bool isShown)
{
    if (isShown == m_isShowingEditor)
    {
        return;
    }
    m_isShowingEditor = isShown;
    m_editBar->Element().Visibility(isShown ? Visibility::Visible : Visibility::Collapsed);
    if (!isShown)
    {
        m_stage->ShowInstead({}, nullptr);
        return;
    }
    m_stage->ShowInstead([this](calloo::DrawingSurface& surface, const calloo::StageColors& colors,
                                int64_t time) { m_roll->Draw(surface, colors, time); },
                         m_roll->Element());
}

void MainWindow::CloseTab(size_t tab)
{
    const auto song = m_services.playback.All().At(tab);
    if (song && (*song)->editor.HasUnsavedChanges())
    {
        AskToSave(tab, [] {});
        return;
    }
    m_services.playback.Close(tab);
}

void MainWindow::CloseActiveTab()
{
    if (m_services.playback.Active())
    {
        CloseTab(m_services.playback.All().IndexOf(m_services.playback.ActiveRef()).value());
    }
}

void MainWindow::AskToSave(size_t tab, std::function<void()> then)
{
    calloo::PlaybackViewModel& playback = m_services.playback;
    if (m_services.dialogs.IsShowing())
    {
        return;
    }
    const calloo::OpenSongRef song = playback.All().At(tab).value();
    // The user should see what this is about.
    playback.Activate(tab);
    const auto close = [&playback, song, then = std::move(then)] {
        // It may have been closed or changed while it was being saved.
        if (const auto place = playback.All().IndexOf(song); place && !song->editor.HasUnsavedChanges())
        {
            playback.Close(*place);
        }
        then();
    };
    slipway::AskAboutUnsavedChanges(
        WindowSurface(), song->name, [this, song, close] { m_services.saver.SaveCopy(song, close); },
        [song, close] {
            song->editor.WasSaved(song->editor.Current());
            close();
        },
        m_services.dialogs);
}

bool MainWindow::MayClose()
{
    const auto& songs = m_services.playback.All().All();
    const auto unsaved = std::ranges::find_if(
        songs, [](const calloo::OpenSongRef& song) { return song->editor.HasUnsavedChanges(); });
    if (unsaved == songs.end())
    {
        return true;
    }
    AskToSave(static_cast<size_t>(unsaved - songs.begin()), [weakSelf = get_weak()] {
        if (const auto self = weakSelf.get(); self && self->MayClose())
        {
            self->Close();
        }
    });
    return false;
}

void MainWindow::AcceptFiles()
{
    using Windows::ApplicationModel::DataTransfer::DataPackageOperation;
    using Windows::ApplicationModel::DataTransfer::StandardDataFormats;
    WindowSurface().AddHandler(UIElement::DragOverEvent(),
                               box_value(DragEventHandler{[](auto&&, DragEventArgs const& args) {
                                   if (args.DataView().Contains(StandardDataFormats::StorageItems()))
                                   {
                                       args.AcceptedOperation(DataPackageOperation::Copy);
                                       args.Handled(true);
                                   }
                               }}),
                               true);
    WindowSurface().AddHandler(
        UIElement::DropEvent(),
        box_value(
            DragEventHandler{[weakSelf = get_weak()](auto&&, DragEventArgs const& args) -> fire_and_forget {
                const auto self = weakSelf.get();
                if (!self || !args.DataView().Contains(StandardDataFormats::StorageItems()))
                {
                    co_return;
                }
                calloo::Services& services = self->m_services;
                try
                {
                    args.Handled(true);
                    const auto items = co_await args.DataView().GetStorageItemsAsync();
                    std::vector<std::wstring> paths;
                    for (Windows::Storage::IStorageItem const& item : items)
                    {
                        if (item.IsOfType(Windows::Storage::StorageItemTypes::File))
                        {
                            paths.emplace_back(item.Path());
                        }
                    }
                    services.playback.Open(paths);
                }
                catch (...)
                {
                    services.errors.ReportCurrentException(L"Dropped files");
                }
            }}),
        true);
}

MainWindow::Takeover MainWindow::HandOver(std::function<void()> arrived)
{
    m_isReplaced = true;
    m_frame->SkipAnimations(true);
    m_services.playback.Disconnect();
    return {m_frame->Place(), std::move(arrived), m_settingsPage != nullptr};
}

void MainWindow::ComeToFront()
{
    m_frame->ComeToFront();
}

void MainWindow::Finish()
{
    m_services.errors.Guard(L"Glass", [&] { m_glass->Disconnect(); });
    m_focusMoved.revoke();
    m_settingsPage.reset();
    m_commands.reset();
    if (m_isReplaced)
    {
        return;
    }
    m_services.playback.Disconnect();
    m_services.dialogs.Clear();
    m_services.errors.Guard(L"Notices", [&] { m_services.notices.Disconnect(); });
    m_services.errors.Guard(L"Window", [&] {
        // The next start should find the window as it was before.
        ShowFullScreen(false);
        m_services.settings.Change(
            [&](calloo::Settings& settings) { settings.shared.window = m_frame->Position(); });
    });
    m_services.errors.Guard(L"Settings", [&] { m_services.settings.SaveNow(); });
    m_services.logger.Write(slipway::LogLevel::Info, L"Main window", L"Window closed");
}

void MainWindow::ToggleSettings()
{
    if (m_settingsPage)
    {
        Update();
        return;
    }
    // The settings need the title bar.
    ShowFullScreen(false);
    const auto run = [weakSelf = get_weak()](auto (MainWindow::*action)()) {
        return [weakSelf, action] {
            if (const auto self = weakSelf.get())
            {
                ((*self).*action)();
            }
        };
    };
    m_settingsPage = std::make_unique<calloo::SettingsPage>(
        m_services, *m_commands,
        calloo::SettingsPage::Actions{.close = run(&MainWindow::ToggleSettings),
                                      .changeLanguage = m_changeLanguage,
                                      .chooseSound = run(&MainWindow::ChooseSoundFont),
                                      .closeWindow = [weakSelf = get_weak()] {
                                          if (const auto self = weakSelf.get())
                                          {
                                              self->Close();
                                          }
                                      }});
    PageHost().Child(m_settingsPage->Element());
    TransportHost().Visibility(Visibility::Collapsed);
}

void MainWindow::Update()
{
    const auto& songs = m_services.playback.All();
    const calloo::OpenSong* active = m_services.playback.Active();
    std::vector<slipway::TabHeader> tabs;
    for (const calloo::OpenSongRef& song : songs.All())
    {
        tabs.push_back(
            {.name = song->name,
             .toolTip = song->path,
             .icon = m_services.icons.Get(Icon::Song),
             .state = song.get() == active ? slipway::TabState::Active : slipway::TabState::Inactive,
             .hasUnsavedChanges = song->editor.HasUnsavedChanges()});
    }
    m_tabs->Show(tabs);
    Title(active ? std::format(L"{} - {}", active->name, calloo::Identity.name) : calloo::Identity.name);
    m_settingsPage.reset();
    TransportHost().Visibility(Visibility::Visible);
    m_transport->ShowSong();
    ShowEditor(active && m_services.editing.IsOpen());
    if (active)
    {
        m_editBar->Update();
        PageHost().Child(m_stage->Element());
        m_stage->Refresh();
        return;
    }
    const auto withSelf = [weakSelf = get_weak()](auto action) {
        return [weakSelf, action] {
            if (const auto self = weakSelf.get())
            {
                action(*self);
            }
        };
    };
    PageHost().Child(
        calloo::CreateEmptyPage(withSelf([](MainWindow& self) { self.OpenFiles(); }),
                                withSelf([](MainWindow& self) { self.m_services.playback.OpenExample(); }),
                                m_services.icons, m_services.errors));
}

void MainWindow::Paint()
{
    m_stage->Paint(WindowSurface().ActualTheme() == ElementTheme::Dark);
}

fire_and_forget MainWindow::OpenFiles()
{
    const auto self = get_strong();
    try
    {
        const Microsoft::Windows::Storage::Pickers::FileOpenPicker picker{AppWindow().Id()};
        picker.FileTypeFilter().Append(L".mid");
        picker.FileTypeFilter().Append(L".midi");
        const auto results = co_await picker.PickMultipleFilesAsync();
        std::vector<std::wstring> paths;
        for (const auto& result : results)
        {
            paths.emplace_back(result.Path());
        }
        m_services.playback.Open(paths);
    }
    catch (...)
    {
        m_services.errors.ReportCurrentException(L"Choice of a file");
    }
}

fire_and_forget MainWindow::ChooseSoundFont()
{
    const auto self = get_strong();
    try
    {
        const Microsoft::Windows::Storage::Pickers::FileOpenPicker picker{AppWindow().Id()};
        picker.FileTypeFilter().Append(L".sf2");
        if (const auto result = co_await picker.PickSingleFileAsync())
        {
            m_services.playback.ChooseSound(std::wstring{result.Path()});
        }
    }
    catch (...)
    {
        m_services.errors.ReportCurrentException(L"Choice of a file");
    }
}

fire_and_forget MainWindow::ChoosePath(std::wstring original, std::function<void(std::wstring path)> chosen)
{
    const auto self = get_strong();
    try
    {
        const std::filesystem::path suggested{original};
        const Microsoft::Windows::Storage::Pickers::FileSavePicker picker{AppWindow().Id()};
        picker.FileTypeChoices().Insert(L"MIDI", single_threaded_vector<hstring>({L".mid"}));
        picker.SuggestedFileName(suggested.stem().wstring() + L".mid");
        picker.SuggestedFolder(suggested.parent_path().wstring());
        if (const auto result = co_await picker.PickSaveFileAsync())
        {
            chosen(std::wstring{result.Path()});
        }
    }
    catch (...)
    {
        m_services.errors.ReportCurrentException(L"Choice of a file");
    }
}

bool MainWindow::IsFullScreen() const
{
    return AppWindow().Presenter().Kind() == Microsoft::UI::Windowing::AppWindowPresenterKind::FullScreen;
}

void MainWindow::LimitPlainKeys()
{
    using Windows::System::VirtualKey;
    const XamlRoot root = WindowSurface().XamlRoot();
    if (!root)
    {
        return;
    }
    auto element = Input::FocusManager::GetFocusedElement(root).try_as<DependencyObject>();
    bool isFree = !element;
    // Dialogs and menus are no children of the window.
    while (element && element != PageHost())
    {
        isFree = element == WindowSurface();
        element = isFree ? nullptr : Media::VisualTreeHelper::GetParent(element);
    }
    for (Input::KeyboardAccelerator const& accelerator : WindowSurface().KeyboardAccelerators())
    {
        const bool isPlain = accelerator.Modifiers() == Windows::System::VirtualKeyModifiers::None &&
                             accelerator.Key() < VirtualKey::F1;
        accelerator.IsEnabled(isFree || !isPlain);
    }
}

void MainWindow::ShowFullScreen(bool isFull)
{
    using Microsoft::UI::Windowing::AppWindowPresenterKind;
    if (isFull != IsFullScreen())
    {
        TitleBarView().Visibility(isFull ? Visibility::Collapsed : Visibility::Visible);
        AppWindow().SetPresenter(isFull ? AppWindowPresenterKind::FullScreen
                                        : AppWindowPresenterKind::Overlapped);
    }
}

} // namespace winrt::Calloo::implementation

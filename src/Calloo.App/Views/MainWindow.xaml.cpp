#include "pch.h"
#include "Views/MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include "Language/Texts.h"
#include "Platform/ComputerKeys.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Controls/UnsavedChanges.h"
#include "Slipway/Controls/StartPage.h"
#include "Slipway/Settings/Welcome.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Themes/Icons.h"
#include "Views/NewSongDialog.h"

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
    ConnectComputerKeys();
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
    // Before that, there is no place for a dialog.
    WindowSurface().Loaded(m_services.errors.Handler(
        get_weak(), L"Recordings", [](MainWindow& self, auto&&, auto&&) { self.OfferLeftRecordings(); }));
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
    Activated([weakSelf = get_weak()](auto&&, WindowActivatedEventArgs const& args) {
        const auto self = weakSelf.get();
        if (!self)
        {
            return;
        }
        self->m_services.errors.Guard(L"Glass", [&] { self->m_glass->Refresh(); });
        if (args.WindowActivationState() == WindowActivationState::Deactivated)
        {
            // From now on, nobody tells when a key is let go.
            self->m_services.errors.Guard(L"Keys", [&] { self->m_services.live.Keys().ReleaseAll(); });
        }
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
        playback, m_services.live, m_services.settings, m_services.icons, m_services.errors,
        [this](const calloo::Part& part) { return m_stage->ColorOf(part); });
    m_stage = std::make_unique<calloo::StageView>(
        playback, m_services.live, m_services.practicing, m_services.settings, m_services.themes,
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
    m_services.live.Connect(withSelf([](MainWindow& self, const calloo::LiveMessage& message) {
                                if (calloo::MessageKind(message.message.status) == calloo::MidiStatus::NoteOn)
                                {
                                    self.m_editBar->Played(message.message.first);
                                }
                            }),
                            withSelf([](MainWindow& self) {
                                self.m_transport->ShowState();
                                self.m_stage->Refresh();
                                self.LimitPlainKeys();
                            }));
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
    m_practiceBar = std::make_unique<calloo::PracticeBar>(m_services.practicing, m_services.settings,
                                                          m_services.icons, m_services.errors);
    m_areas = std::make_unique<calloo::AreaSwitch>([this](calloo::Area area) { ShowArea(area); },
                                                   m_services.icons, m_services.errors);
    Controls::StackPanel tools;
    tools.Orientation(Controls::Orientation::Horizontal);
    tools.Margin(slipway::ThemeResource<Thickness>(L"ToolRowMargin"));
    for (const FrameworkElement& element :
         {m_areas->Element(), m_editBar->Element(), m_practiceBar->Element()})
    {
        tools.Children().Append(element);
    }
    Controls::StackPanel bars;
    bars.Children().Append(tools);
    bars.Children().Append(m_transport->Element());
    m_editBar->Element().Visibility(Visibility::Collapsed);
    TransportHost().Child(bars);
    m_services.practicing.Connect([this] { m_practiceBar->Update(); },
                                  [this](const calloo::Practicing::Totals& totals) {
                                      calloo::ShowPracticeOverview(WindowSurface(), totals,
                                                                   m_services.practicing, m_services.dialogs);
                                  });
}

calloo::Area MainWindow::CurrentArea() const
{
    if (m_services.editing.IsOpen())
    {
        return calloo::Area::Edit;
    }
    return m_services.practicing.IsOpen() ? calloo::Area::Practice : calloo::Area::Play;
}

void MainWindow::ShowArea(calloo::Area area)
{
    if (m_services.editing.IsOpen() != (area == calloo::Area::Edit))
    {
        m_services.editing.Toggle();
    }
    if (area == calloo::Area::Practice)
    {
        // The music waits for nobody while it is recording.
        m_services.recording.Stop();
    }
    m_services.practicing.Open(area == calloo::Area::Practice);
    Update();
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
    // What it contains so far belongs to the question below.
    m_services.recording.Stop();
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
    const auto close = [&playback, &recording = m_services.recording, song, then = std::move(then)] {
        recording.TidyUp();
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
    m_services.recording.Stop();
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
    m_services.live.Disconnect();
    m_services.practicing.Disconnect();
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
    m_stage->Close();
    if (m_isReplaced)
    {
        return;
    }
    m_services.playback.Disconnect();
    m_services.live.Disconnect();
    m_services.practicing.Disconnect();
    m_services.errors.Guard(L"Recordings", [&] { m_services.recording.Finish(); });
    m_services.errors.Guard(L"Practice", [&] { m_services.practicing.Finish(); });
    m_services.dialogs.Clear();
    m_services.errors.Guard(L"Notices", [&] { m_services.notices.Disconnect(); });
    m_services.errors.Guard(L"Window", [&] {
        // The next start should find the window as it was before.
        ShowFullScreen(false);
        m_services.settings.Change(
            [&](calloo::Settings& settings) { settings.shared.window = m_frame->Position(); });
    });
    m_services.errors.Guard(L"Settings", [&] { m_services.settings.SaveNow(); });
    m_services.errors.Guard(L"Update", [&] { m_services.updates.InstallAfterClosing(); });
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
    m_services.recording.TidyUp();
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
    m_areas->Show(CurrentArea());
    m_areas->Element().Visibility(active ? Visibility::Visible : Visibility::Collapsed);
    const bool isPracticing = active && CurrentArea() == calloo::Area::Practice;
    m_practiceBar->Element().Visibility(isPracticing ? Visibility::Visible : Visibility::Collapsed);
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
    const calloo::Texts& texts = calloo::CurrentTexts();
    PageHost().Child(slipway::CreateStartPage(
        {.logo = Icon::Calloo,
         .title = texts.emptyTitle(),
         .hint = texts.emptyHint(),
         .actions = {{texts.open(), withSelf([](MainWindow& self) { self.OpenFiles(); })},
                     {texts.openExample(),
                      withSelf([](MainWindow& self) { self.m_services.playback.OpenExample(); })},
                     {texts.newSong(), withSelf([](MainWindow& self) { self.CreateNewSong(); })}},
         .recentTitle = texts.recentFiles(),
         .fileIcon = Icon::Song,
         .recentFiles = m_services.recentFiles.All(),
         .openRecent = [&playback =
                            m_services.playback](const std::wstring& path) { playback.Open({path}); }},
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
    m_hasPlainKeys = isFree;
    calloo::LivePlaying& live = m_services.live;
    if (!isFree)
    {
        live.Keys().ReleaseAll();
    }
    const auto playsPiano = [&live](VirtualKey key) {
        return live.UsesComputerKeys() &&
               calloo::OnScreenKeyboard::IsPianoKey(calloo::ScanCodeOfKey(static_cast<uint32_t>(key)));
    };
    for (Input::KeyboardAccelerator const& accelerator : WindowSurface().KeyboardAccelerators())
    {
        const bool isPlain = accelerator.Modifiers() == Windows::System::VirtualKeyModifiers::None &&
                             accelerator.Key() < VirtualKey::F1;
        accelerator.IsEnabled(!isPlain || (isFree && !playsPiano(accelerator.Key())));
    }
}

void MainWindow::ConnectComputerKeys()
{
    using Input::KeyRoutedEventArgs;
    const auto isHeld = [](Windows::System::VirtualKey key) {
        return (Microsoft::UI::Input::InputKeyboardSource::GetKeyStateForCurrentThread(key) &
                Windows::UI::Core::CoreVirtualKeyStates::Down) !=
               Windows::UI::Core::CoreVirtualKeyStates::None;
    };
    WindowSurface().PreviewKeyDown(m_services.errors.Handler(
        get_weak(), L"Computer keys", [isHeld](MainWindow& self, auto&&, KeyRoutedEventArgs const& args) {
            using Windows::System::VirtualKey;
            calloo::LivePlaying& live = self.m_services.live;
            const uint32_t scanCode = args.KeyStatus().ScanCode;
            // With one of these it is a shortcut.
            const bool isShortcut =
                isHeld(VirtualKey::Control) || isHeld(VirtualKey::Menu) || isHeld(VirtualKey::LeftWindows);
            if (live.UsesComputerKeys() && self.m_hasPlainKeys && !isShortcut &&
                calloo::OnScreenKeyboard::IsPianoKey(scanCode))
            {
                live.Keys().Press(scanCode);
                args.Handled(true);
            }
        }));
    WindowSurface().PreviewKeyUp(m_services.errors.Handler(
        get_weak(), L"Computer keys", [](MainWindow& self, auto&&, KeyRoutedEventArgs const& args) {
            if (self.m_services.live.UsesComputerKeys())
            {
                self.m_services.live.Keys().Release(args.KeyStatus().ScanCode);
            }
        }));
}

void MainWindow::CreateNewSong()
{
    if (m_services.dialogs.IsShowing())
    {
        return;
    }
    calloo::AskForNewSong(
        WindowSurface(),
        [&playback = m_services.playback](const calloo::NewSong& options) {
            playback.Show(std::make_shared<calloo::OpenSong>(
                calloo::CurrentTexts().newSong(),
                std::make_shared<const calloo::Song>(calloo::CreateSong(options)),
                calloo::OpenSong::Origin::Program));
        },
        m_services.dialogs, m_services.errors);
}

void MainWindow::ToggleRecording()
{
    if (m_services.playback.Active())
    {
        m_services.recording.Toggle();
    }
    else
    {
        CreateNewSong();
    }
}

void MainWindow::OfferLeftRecordings()
{
    m_services.recording.FindLeft([weakSelf = get_weak()](std::vector<calloo::LeftRecording> recordings) {
        const auto self = weakSelf.get();
        if (!self)
        {
            return;
        }
        const calloo::Texts& texts = calloo::CurrentTexts();
        const auto dialog =
            slipway::BuildDialog(self->WindowSurface(), texts.recordingsFound(),
                                 slipway::CreateText(texts.recordingsFoundHint(), L"FormTextStyle"));
        dialog.PrimaryButtonText(texts.restore());
        dialog.SecondaryButtonText(texts.discard());
        // Asks again at the next start.
        dialog.CloseButtonText(texts.notNow());
        self->m_services.dialogs.Show(
            dialog, [&recording = self->m_services.recording,
                     recordings = std::move(recordings)](Controls::ContentDialogResult chosen) {
                if (chosen == Controls::ContentDialogResult::Primary)
                {
                    recording.Restore(recordings);
                }
                else if (chosen == Controls::ContentDialogResult::Secondary)
                {
                    recording.Discard(recordings);
                }
            });
    });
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

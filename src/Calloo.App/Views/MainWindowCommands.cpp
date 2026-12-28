#include "pch.h"
#include "Views/MainWindow.xaml.h"

#include "Language/Texts.h"
#include "Slipway/Controls/CommandSearch.h"
#include "Themes/Icons.h"

// What the window can do: its commands with their shortcuts, and the menu that shows them.
namespace winrt::Calloo::implementation
{

namespace Icon = calloo::Icon;
using namespace Microsoft::UI::Xaml;

namespace
{

constexpr double SecondsPerJump = 5;
// In percent.
constexpr int SpeedStep = 5;

} // namespace

void MainWindow::AddCommand(const wchar_t* id, const wchar_t* name, slipway::IconName icon,
                            std::optional<slipway::Shortcut> shortcut, void (*execute)(MainWindow& self),
                            std::function<bool()> canExecute, Controls::Button const& button)
{
    m_commands->Add({.id = slipway::CommandName{id},
                     .name = name,
                     .shortcut = std::move(shortcut),
                     .canExecute = std::move(canExecute),
                     .execute =
                         [weakSelf = get_weak(), execute] {
                             if (const auto self = weakSelf.get())
                             {
                                 execute(*self);
                             }
                         },
                     .isChecked = [] { return false; },
                     .icon = icon},
                    button);
}

void MainWindow::AddCommands()
{
    using Windows::System::VirtualKey;
    using Windows::System::VirtualKeyModifiers;
    constexpr auto Control = VirtualKeyModifiers::Control;
    constexpr auto Shift = VirtualKeyModifiers::Shift;
    m_commands = std::make_unique<slipway::WindowCommands>(WindowSurface(), m_services.shortcuts,
                                                           m_services.icons, m_services.errors);
    const calloo::Texts& texts = calloo::CurrentTexts();
    const slipway::Texts& common = slipway::CurrentTexts();
    AddCommand(
        L"menu", texts.menu(), Icon::More, slipway::Shortcut{VirtualKey::F10},
        [](MainWindow& self) { self.ShowMenu(); }, [] { return true; }, MenuButton());
    AddCommand(L"open", texts.open(), Icon::Open, slipway::Shortcut{VirtualKey::O, Control},
               [](MainWindow& self) { self.OpenFiles(); });
    AddCommand(L"example", texts.openExample(), Icon::Example, std::nullopt,
               [](MainWindow& self) { self.m_services.playback.OpenExample(); });
    const auto hasSong = [&playback = m_services.playback] { return playback.Active() != nullptr; };
    AddCommand(
        L"saveCopy", texts.saveCopy(), Icon::SaveCopy, slipway::Shortcut{VirtualKey::S, Control},
        [](MainWindow& self) { self.m_services.saver.SaveCopy(self.m_services.playback.ActiveRef()); },
        hasSong);
    AddCommand(
        L"saveAs", texts.saveAs(), Icon::SaveAs, slipway::Shortcut{VirtualKey::S, Control | Shift},
        [](MainWindow& self) { self.m_services.saver.SaveAs(self.m_services.playback.ActiveRef()); },
        hasSong);
    const auto hasSeveralTabs = [&playback = m_services.playback] { return playback.All().HasSeveral(); };
    AddCommand(
        L"closeTab", common.closeTab(), Icon::CloseTab, slipway::Shortcut{VirtualKey::W, Control},
        [](MainWindow& self) { self.CloseActiveTab(); }, hasSong);
    AddCommand(
        L"nextTab", texts.nextTab(), Icon::Forward, slipway::Shortcut{VirtualKey::Tab, Control},
        [](MainWindow& self) { self.m_services.playback.ActivateNeighbor(1); }, hasSeveralTabs);
    AddCommand(
        L"previousTab", texts.previousTab(), Icon::Back, slipway::Shortcut{VirtualKey::Tab, Control | Shift},
        [](MainWindow& self) { self.m_services.playback.ActivateNeighbor(-1); }, hasSeveralTabs);

    constexpr auto None = VirtualKeyModifiers::None;
    AddCommand(
        L"play", texts.play(), Icon::Play, slipway::Shortcut{VirtualKey::Space, None},
        [](MainWindow& self) { self.m_services.playback.TogglePlaying(); }, hasSong);
    AddCommand(
        L"toStart", texts.toStart(), Icon::ToStart, slipway::Shortcut{VirtualKey::Home, None},
        [](MainWindow& self) { self.m_services.playback.JumpTo(0); }, hasSong);
    AddCommand(
        L"back", texts.back(), Icon::Back, slipway::Shortcut{VirtualKey::Left, None},
        [](MainWindow& self) { self.m_services.playback.JumpBySeconds(-SecondsPerJump); }, hasSong);
    AddCommand(
        L"forward", texts.forward(), Icon::Forward, slipway::Shortcut{VirtualKey::Right, None},
        [](MainWindow& self) { self.m_services.playback.JumpBySeconds(SecondsPerJump); }, hasSong);
    AddCommand(L"fullScreen", texts.fullScreen(), Icon::FullScreen, slipway::Shortcut{VirtualKey::F11, None},
               [](MainWindow& self) { self.ShowFullScreen(!self.IsFullScreen()); });
    WindowSurface().KeyDown(m_services.errors.Handler(
        get_weak(), L"Full screen", [](MainWindow& self, auto&&, Input::KeyRoutedEventArgs const& args) {
            if (args.Key() == VirtualKey::Escape && self.IsFullScreen())
            {
                self.ShowFullScreen(false);
                args.Handled(true);
            }
        }));
    AddPracticeCommands();
    AddRecordingCommands();
    AddEditCommands();
    m_transport->RecordButton().Click(m_services.errors.Handler(
        get_weak(), L"Record", [](MainWindow& self, auto&&, auto&&) { self.ToggleRecording(); }));
    m_transport->PlayButton().Click(
        m_services.errors.Handler(get_weak(), L"Play", [](MainWindow& self, auto&&, auto&&) {
            self.m_services.playback.TogglePlaying();
        }));
    m_focusMoved = Input::FocusManager::GotFocus(
        auto_revoke, m_services.errors.Handler(get_weak(), L"Keys", [](MainWindow& self, auto&&, auto&&) {
            self.LimitPlainKeys();
        }));
    AddCommand(L"commandSearch", common.commandSearch(), Icon::Search,
               slipway::Shortcut{VirtualKey::P, Control | Shift},
               [](MainWindow& self) { self.SearchCommands(); });
    AddCommand(
        L"settings", common.settings(), Icon::Settings, std::nullopt,
        [](MainWindow& self) { self.ToggleSettings(); }, [] { return true; }, SettingsButton());
}

void MainWindow::AddPracticeCommands()
{
    using Windows::System::VirtualKey;
    constexpr auto None = Windows::System::VirtualKeyModifiers::None;
    const calloo::Texts& texts = calloo::CurrentTexts();
    const auto hasSong = [&playback = m_services.playback] { return playback.Active() != nullptr; };
    AddCommand(
        L"slower", texts.slower(), Icon::Speed, slipway::Shortcut{VirtualKey::Down, None},
        [](MainWindow& self) { self.m_services.playback.ChangeSpeed(-SpeedStep); }, hasSong);
    AddCommand(
        L"faster", texts.faster(), Icon::Speed, slipway::Shortcut{VirtualKey::Up, None},
        [](MainWindow& self) { self.m_services.playback.ChangeSpeed(SpeedStep); }, hasSong);
    AddCommand(
        L"loop", texts.loop(), Icon::Loop, slipway::Shortcut{VirtualKey::L, None},
        [](MainWindow& self) { self.m_services.playback.ToggleLoop(); }, hasSong);
    AddCommand(
        L"loopStart", texts.loopStart(), Icon::Loop, slipway::Shortcut{VirtualKey::A, None},
        [](MainWindow& self) { self.m_services.playback.StartLoopHere(); }, hasSong);
    AddCommand(
        L"loopEnd", texts.loopEnd(), Icon::Loop, slipway::Shortcut{VirtualKey::B, None},
        [](MainWindow& self) { self.m_services.playback.EndLoopHere(); }, hasSong);
    AddCommand(
        L"metronome", texts.metronome(), Icon::Metronome, slipway::Shortcut{VirtualKey::M, None},
        [](MainWindow& self) { self.m_services.playback.ToggleMetronome(); }, hasSong);
    AddCommand(
        L"practice", texts.practice(), Icon::Practice,
        slipway::Shortcut{VirtualKey::U, Windows::System::VirtualKeyModifiers::Control},
        [](MainWindow& self) {
            self.ShowArea(self.m_services.practicing.IsOpen() ? calloo::Area::Play : calloo::Area::Practice);
        },
        hasSong);
    AddCommand(
        L"waitsForMe", texts.waitsForMe(), Icon::Waits, slipway::Shortcut{VirtualKey::W, None},
        [](MainWindow& self) { self.m_practiceBar->ToggleWaiting(); },
        [&practicing = m_services.practicing, hasSong] { return practicing.IsOpen() && hasSong(); });
}

void MainWindow::AddRecordingCommands()
{
    using Windows::System::VirtualKey;
    using Windows::System::VirtualKeyModifiers;
    constexpr auto None = VirtualKeyModifiers::None;
    const calloo::Texts& texts = calloo::CurrentTexts();
    AddCommand(L"newSong", texts.newSong(), Icon::NewSong,
               slipway::Shortcut{VirtualKey::N, VirtualKeyModifiers::Control},
               [](MainWindow& self) { self.CreateNewSong(); });
    AddCommand(L"record", texts.record(), Icon::Record, slipway::Shortcut{VirtualKey::R, None},
               [](MainWindow& self) { self.ToggleRecording(); });
    AddCommand(L"computerKeys", texts.computerKeys(), Icon::Keyboard, slipway::Shortcut{VirtualKey::F9, None},
               [](MainWindow& self) {
                   self.m_services.live.UseComputerKeys(!self.m_services.live.UsesComputerKeys());
               });
    const auto usesKeys = [&live = m_services.live] { return live.UsesComputerKeys(); };
    AddCommand(
        L"keysOctaveUp", texts.keysOctaveUp(), Icon::Keyboard, slipway::Shortcut{VirtualKey::PageUp, None},
        [](MainWindow& self) { self.m_services.live.SetOctave(self.m_services.live.Keys().Octave() + 1); },
        usesKeys);
    AddCommand(
        L"keysOctaveDown", texts.keysOctaveDown(), Icon::Keyboard,
        slipway::Shortcut{VirtualKey::PageDown, None},
        [](MainWindow& self) { self.m_services.live.SetOctave(self.m_services.live.Keys().Octave() - 1); },
        usesKeys);
}

void MainWindow::AddEditCommands()
{
    using Windows::System::VirtualKey;
    using Windows::System::VirtualKeyModifiers;
    constexpr auto Control = VirtualKeyModifiers::Control;
    constexpr auto Shift = VirtualKeyModifiers::Shift;
    const calloo::Texts& texts = calloo::CurrentTexts();
    const calloo::SongEditing& editing = m_services.editing;
    AddCommand(
        L"edit", texts.edit(), Icon::Edit, slipway::Shortcut{VirtualKey::E, Control},
        [](MainWindow& self) {
            self.ShowArea(self.m_services.editing.IsOpen() ? calloo::Area::Play : calloo::Area::Edit);
        },
        [&playback = m_services.playback] { return playback.Active() != nullptr; });
    const auto canUndo = [&editing] { return editing.IsOpen() && editing.CanUndo(); };
    AddCommand(
        L"undo", texts.undo(), Icon::Undo, slipway::Shortcut{VirtualKey::Z, Control},
        [](MainWindow& self) { self.m_services.editing.Undo(); }, canUndo, m_editBar->UndoButton());
    const auto canRedo = [&editing] { return editing.IsOpen() && editing.CanRedo(); };
    AddCommand(
        L"redo", texts.redo(), Icon::Redo, slipway::Shortcut{VirtualKey::Y, Control},
        [](MainWindow& self) { self.m_services.editing.Redo(); }, canRedo, m_editBar->RedoButton());
    AddCommand(
        L"selectAll", texts.selectAll(), Icon::SelectAll, slipway::Shortcut{VirtualKey::A, Control},
        [](MainWindow& self) {
            self.m_services.editing.SelectAll();
            self.Update();
        },
        [&editing, &playback = m_services.playback] { return editing.IsOpen() && playback.Active(); });
    const auto hasSelection = [&editing, &playback = m_services.playback] {
        return editing.IsOpen() && playback.Active() && !editing.Selection().empty();
    };
    const auto add = [&](const wchar_t* id, const wchar_t* name, slipway::IconName icon,
                         slipway::Shortcut shortcut, void (*execute)(MainWindow& self)) {
        AddCommand(id, name, icon, std::move(shortcut), execute, hasSelection);
    };
    add(L"deleteNotes", texts.deleteNotes(), Icon::DeleteNotes, {VirtualKey::Delete},
        [](MainWindow& self) { self.m_services.editing.DeleteSelection(); });
    add(L"semitoneUp", texts.semitoneUp(), Icon::Notes, {VirtualKey::Up, Control},
        [](MainWindow& self) { self.m_services.editing.TransposeSelection(1); });
    add(L"semitoneDown", texts.semitoneDown(), Icon::Notes, {VirtualKey::Down, Control},
        [](MainWindow& self) { self.m_services.editing.TransposeSelection(-1); });
    add(L"octaveUp", texts.octaveUp(), Icon::Notes, {VirtualKey::Up, Control | Shift},
        [](MainWindow& self) { self.m_services.editing.TransposeSelection(calloo::KeysPerOctave); });
    add(L"octaveDown", texts.octaveDown(), Icon::Notes, {VirtualKey::Down, Control | Shift},
        [](MainWindow& self) { self.m_services.editing.TransposeSelection(-calloo::KeysPerOctave); });
    add(L"earlier", texts.earlier(), Icon::Back, {VirtualKey::Left, Control},
        [](MainWindow& self) { self.m_services.editing.MoveSelection(-1); });
    add(L"later", texts.later(), Icon::Forward, {VirtualKey::Right, Control},
        [](MainWindow& self) { self.m_services.editing.MoveSelection(1); });
}

void MainWindow::AddToMenu(slipway::CommandMenu& menu, std::initializer_list<const wchar_t*> names) const
{
    for (const wchar_t* name : names)
    {
        const auto found = std::ranges::find_if(m_commands->All(), [name](const slipway::Command& command) {
            return *command.id == slipway::CommandName{name};
        });
        if (found == m_commands->All().end())
        {
            menu.AddSeparator();
        }
        else
        {
            menu.Add(*found);
        }
    }
}

void MainWindow::ShowMenu()
{
    slipway::CommandMenu menu{m_services.icons, m_services.errors};
    AddToMenu(menu, {L"newSong", L"open"});
    AddRecentFiles(menu);
    AddToMenu(menu, {L"example", L"", L"practice", L"edit", L"saveCopy", L"saveAs", L"closeTab", L"", L"play",
                     L"toStart", L"record", L"fullScreen", L"", L"commandSearch", L"settings"});
    menu.Show(MenuButton(), std::nullopt);
}

void MainWindow::AddRecentFiles(slipway::CommandMenu& menu) const
{
    std::vector<slipway::Command> files;
    for (const std::wstring& path : m_services.recentFiles.All())
    {
        files.push_back({.name = path,
                         .canExecute = [] { return true; },
                         .execute = [&playback = m_services.playback, path] { playback.Open({path}); },
                         .isChecked = [] { return false; }});
    }
    if (!files.empty())
    {
        menu.AddOptions(calloo::CurrentTexts().recentFiles(), Icon::Recent, {files});
    }
}

void MainWindow::SearchCommands()
{
    if (m_services.dialogs.IsShowing())
    {
        return;
    }
    std::vector<slipway::Command> commands = m_commands->All();
    std::erase_if(commands, [](const slipway::Command& command) {
        return *command.id == slipway::CommandName{L"commandSearch"} ||
               *command.id == slipway::CommandName{L"menu"};
    });
    slipway::ShowCommandSearch(WindowSurface(), std::move(commands), m_services.dialogs, m_services.icons,
                               m_services.errors);
}

} // namespace winrt::Calloo::implementation

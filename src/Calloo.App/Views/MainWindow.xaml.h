#pragma once

#include <winrt/Slipway.h>

#include "MainWindow.g.h"

#include "Composition/Services.h"
#include "Slipway/Commands/WindowCommands.h"
#include "Slipway/Controls/CommandMenu.h"
#include "Slipway/Controls/TabStrip.h"
#include "Slipway/Themes/DesktopGlass.h"
#include "Slipway/Window/WindowFrame.h"
#include "Views/AreaSwitch.h"
#include "Views/EditBar.h"
#include "Views/PianoRollView.h"
#include "Views/PracticeBar.h"
#include "Views/SettingsPage.h"
#include "Views/StageView.h"
#include "Views/TransportBar.h"

namespace winrt::Calloo::implementation
{

struct MainWindow : MainWindowT<MainWindow>
{
    // What a new window needs to take the place of this one.
    struct Takeover
    {
        slipway::WindowPlace place;
        std::function<void()> arrived;
        bool isShowingSettings{};
    };

    MainWindow(calloo::Services& services, std::function<void()> changeLanguage,
               std::optional<Takeover> takeover);

    void InitializeComponent();

    [[nodiscard]] Takeover HandOver(std::function<void()> arrived);
    void ComeToFront();

private:
    void ConnectWindow();
    void ConnectSongs();
    void ConnectEditor();
    // The keys of the computer play while the user has turned that on.
    void ConnectComputerKeys();
    void AcceptFiles();
    void Finish();
    void AddCommand(
        const wchar_t* id, const wchar_t* name, slipway::IconName icon,
        std::optional<slipway::Shortcut> shortcut, void (*execute)(MainWindow& self),
        std::function<bool()> canExecute = [] { return true; },
        Microsoft::UI::Xaml::Controls::Button const& button = nullptr);
    void AddCommands();
    // What one sets while practicing: speed, loop and metronome.
    void AddPracticeCommands();
    void AddRecordingCommands();
    void AddEditCommands();
    void CreateNewSong();
    // Also when there is no song yet.
    void ToggleRecording();
    void OfferLeftRecordings();
    void ShowMenu();
    // The commands with these names, in this order. An empty name stands for a line.
    void AddToMenu(slipway::CommandMenu& menu, std::initializer_list<const wchar_t*> names) const;
    void AddRecentFiles(slipway::CommandMenu& menu) const;
    void SearchCommands();
    void ToggleSettings();
    // Shows the tabs and the active song. Leaves the settings.
    void Update();
    void Paint();
    void ShowEditor(bool isShown);
    void ShowArea(calloo::Area area);
    [[nodiscard]] calloo::Area CurrentArea() const;
    // Asks first if something would be lost.
    void CloseTab(size_t tab);
    void CloseActiveTab();
    // Asks about the first song that is not saved, and closes the window after the last one.
    [[nodiscard]] bool MayClose();
    void AskToSave(size_t tab, std::function<void()> then);
    winrt::fire_and_forget OpenFiles();
    winrt::fire_and_forget ChooseSoundFont();
    winrt::fire_and_forget ChoosePath(std::wstring original, std::function<void(std::wstring path)> chosen);
    [[nodiscard]] bool IsFullScreen() const;
    void ShowFullScreen(bool isFull);
    // Keys such as the space bar belong to whatever has the focus in a dialog or on a page.
    void LimitPlainKeys();

    calloo::Services& m_services;
    std::function<void()> m_changeLanguage;
    std::optional<Takeover> m_takeover;
    bool m_isReplaced{};
    std::unique_ptr<slipway::WindowFrame> m_frame;
    com_ptr<slipway::DesktopGlass> m_glass;
    std::unique_ptr<slipway::WindowCommands> m_commands;
    std::unique_ptr<slipway::TabStrip> m_tabs;
    std::unique_ptr<calloo::StageView> m_stage;
    std::unique_ptr<calloo::TransportBar> m_transport;
    std::unique_ptr<calloo::PianoRollView> m_roll;
    std::unique_ptr<calloo::EditBar> m_editBar;
    std::unique_ptr<calloo::PracticeBar> m_practiceBar;
    std::unique_ptr<calloo::AreaSwitch> m_areas;
    bool m_isShowingEditor{};
    // Whether plain keys belong to the window at the moment.
    bool m_hasPlainKeys{true};
    Microsoft::UI::Xaml::Input::FocusManager::GotFocus_revoker m_focusMoved;
    // Only while the settings are visible.
    std::unique_ptr<calloo::SettingsPage> m_settingsPage;
};

} // namespace winrt::Calloo::implementation

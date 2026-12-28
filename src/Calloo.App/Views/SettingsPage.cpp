#include "pch.h"
#include "Views/SettingsPage.h"

#include "Language/Texts.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Controls/SettingsCard.h"
#include "Slipway/Controls/SwitchButton.h"
#include "Slipway/Controls/ValueSlider.h"
#include "Slipway/Settings/CommonCards.h"
#include "Slipway/Settings/ShortcutsCard.h"
#include "Slipway/Settings/Slipway.AppearanceView.xaml.h"
#include "Themes/Icons.h"
#include "Views/PracticeBar.h"

namespace calloo
{

namespace
{

void OpenWithWindows(const std::wstring& address)
{
    ShellExecuteW(nullptr, L"open", address.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

} // namespace

SettingsPage::SettingsPage(Services& services, const slipway::WindowCommands& commands, Actions actions)
    : m_services{services}, m_commands{commands}, m_actions{std::move(actions)},
      m_page{winrt::make_self<TopicsPage>(slipway::CurrentTexts().settings(), services.scrolling,
                                          services.icons, services.errors, m_actions.close)}
{
    AddTopics();
    m_updatesChanged = m_services.updates.Changed(
        [this] { m_services.errors.Guard(L"Updates", [&] { m_page->Update(); }); });
}

SettingsPage::~SettingsPage()
{
    m_services.updates.Changed(m_updatesChanged);
}

winrt::Microsoft::UI::Xaml::FrameworkElement SettingsPage::Element() const
{
    return *m_page;
}

void SettingsPage::OpenLanguage()
{
    m_page->Open(m_language);
}

void SettingsPage::AddTopics()
{
    const slipway::Texts& texts = slipway::CurrentTexts();
    const auto first = m_page->AddTopic(texts.appearance(), Icon::Look, [this] { ShowAppearance(); });
    m_page->AddTopic(CurrentTexts().playback(), Icon::Stage, [this] { ShowPlayback(); });
    m_page->AddTopic(texts.mouseAndKeyboard(), Icon::Mouse, [this] {
        slipway::AddScrollingCard(*m_page, m_services.sections, m_services.scrolling, m_services.errors);
        slipway::AddShortcutsCard(
            *m_page, m_services.sections, [this] { return m_commands.All(); }, {}, m_services.shortcuts,
            m_services.icons, m_services.errors);
    });
    m_language = m_page->AddTopic(texts.language(), Icon::Language, [this] {
        slipway::AddLanguageCard(*m_page, m_services.sections, m_services.settings, m_services.icons,
                                 m_services.errors, m_actions.changeLanguage);
    });
    m_page->AddTopic(texts.about(Identity.name).c_str(), Icon::Update, [this] { ShowAbout(); });
    m_page->Open(first);
}

void SettingsPage::ShowAppearance()
{
    m_page->Page().Children().Append(winrt::make<winrt::Slipway::implementation::AppearanceView>(
        m_services.themes, m_services.background, m_services.chooser,
        [] { OpenWithWindows(L"ms-settings:colors"); }, m_services.sections, m_services.icons,
        m_services.errors));
}

void SettingsPage::ShowPlayback()
{
    AddStageCard();
    AddNoteNamesCard();
    AddSoundCard();
    AddPracticeCard();
}

std::function<void(bool)> SettingsPage::Switching(bool StageSettings::* value)
{
    return [&settings = m_services.settings, value](bool isOn) {
        settings.Change([&](Settings& all) { all.stage.*value = isOn; });
    };
}

void SettingsPage::AddStageCard()
{
    const Texts& texts = CurrentTexts();
    UserSettings& settings = m_services.settings;
    const StageSettings& stage = settings.Current().stage;
    const auto card = slipway::AddCard(m_page->Page(), m_services.sections, texts.stage(), L"settings.stage");
    const auto coloring = [&](const wchar_t* name, NoteColoring value) {
        return slipway::SettingChoice{name, stage.coloring == value, [&settings, value] {
                                          settings.Change([&](Settings& all) { all.stage.coloring = value; });
                                      }};
    };
    slipway::AddChoices(
        card, texts.noteColors(),
        {coloring(texts.byTrack(), NoteColoring::ByPart), coloring(texts.byHand(), NoteColoring::ByHand)},
        m_services.errors);
    const auto keys = [&](const wchar_t* name, bool value) {
        return slipway::SettingChoice{
            name, stage.showsAllKeys == value,
            [&settings, value] { settings.Change([&](Settings& all) { all.stage.showsAllKeys = value; }); }};
    };
    slipway::AddChoices(card, texts.keyboard(),
                        {keys(texts.neededKeys(), false), keys(texts.allKeys(), true)}, m_services.errors);
    const slipway::ValueSlider fallSpeed{
        {.name = texts.fallSpeed(),
         .unit = L"%",
         .factor = 100,
         .minimum = StageSettings::SlowestFall,
         .maximum = StageSettings::FastestFall,
         .step = 10,
         .read = [&settings] { return settings.Current().stage.fallSpeed; },
         .write = [&settings](
                      double value) { settings.Change([&](Settings& all) { all.stage.fallSpeed = value; }); },
         .reset = [&settings] { settings.Change([](Settings& all) { all.stage.fallSpeed = 1; }); }},
        m_services.errors};
    card.Children().Append(fallSpeed.Element());
    card.Children().Append(slipway::CreateSwitchButton(texts.glow(), stage.glows, m_services.errors,
                                                       Switching(&StageSettings::glows)));
}

void SettingsPage::AddNoteNamesCard()
{
    const Texts& texts = CurrentTexts();
    UserSettings& settings = m_services.settings;
    const StageSettings& stage = settings.Current().stage;
    const auto card =
        slipway::AddCard(m_page->Page(), m_services.sections, texts.noteNames(), L"settings.noteNames");
    card.Children().Append(slipway::CreateSwitchButton(
        texts.namesOnKeys(), stage.namesKeys, m_services.errors, Switching(&StageSettings::namesKeys)));
    card.Children().Append(slipway::CreateSwitchButton(
        texts.namesOnNotes(), stage.namesNotes, m_services.errors, Switching(&StageSettings::namesNotes)));
    const auto naming = [&](const wchar_t* name, NoteNaming value) {
        return slipway::SettingChoice{name, stage.Naming() == value, [&settings, value] {
                                          settings.Change([&](Settings& all) { all.stage.naming = value; });
                                      }};
    };
    slipway::AddChoices(card, texts.spelling(),
                        {naming(texts.internationalNames(), NoteNaming::International),
                         naming(texts.germanNames(), NoteNaming::German)},
                        m_services.errors);
}

void SettingsPage::AddSoundCard()
{
    const Texts& texts = CurrentTexts();
    UserSettings& settings = m_services.settings;
    const auto card = slipway::AddCard(m_page->Page(), m_services.sections, texts.sound(), L"settings.sound");
    slipway::AddHint(card, texts.soundHint());
    slipway::AddButton(card, texts.chooseSound(), m_services.errors, m_actions.chooseSound);
    slipway::AddButton(card, texts.shippedPiano(), m_services.errors,
                       [&playback = m_services.playback] { playback.ChooseSound({}); });
    const slipway::ValueSlider delay{
        {.name = texts.soundDelay(),
         .unit = L"ms",
         .factor = 1,
         .minimum = StageSettings::LeastDelay,
         .maximum = StageSettings::MostDelay,
         .step = 5,
         .read = [&settings] { return settings.Current().stage.soundDelay; },
         .write =
             [&settings](double value) {
                 settings.Change([&](Settings& all) { all.stage.soundDelay = value; });
             },
         .reset = [&settings] { settings.Change([](Settings& all) { all.stage.soundDelay = 0; }); }},
        m_services.errors};
    card.Children().Append(delay.Element());
    slipway::AddHint(card, texts.soundDelayHint());
}

void SettingsPage::AddPracticeCard()
{
    const Texts& texts = CurrentTexts();
    const auto card =
        slipway::AddCard(m_page->Page(), m_services.sections, texts.practice(), L"settings.practice");
    card.Children().Append(CreateWindowSlider(m_services.settings, m_services.practicing, m_services.errors));
    slipway::AddHint(card, texts.timeWindowHint());
    slipway::AddHint(card, texts.deletePracticeHint());
    slipway::AddButton(card, texts.deletePractice(), m_services.errors,
                       [&practicing = m_services.practicing] { practicing.DeleteAll(); });
}

void SettingsPage::ShowAbout()
{
    slipway::AddAboutCard(
        *m_page, m_services.sections,
        {.program = Identity,
         .version = Version,
         .author = L"xcruell",
         .logo = Icon::Calloo,
         .credits = CurrentTexts().credits(),
         .openLicenses = [] { OpenWithWindows((slipway::ProgramDirectory() / L"licenses").wstring()); }},
        m_services.icons, m_services.errors);
    slipway::AddOtherProgramsCard(*m_page, m_services.sections, Identity, m_services.errors);
    slipway::AddUpdateCard(*m_page, m_services.sections, m_services.updates, m_services.errors,
                           m_actions.closeWindow);
}

} // namespace calloo

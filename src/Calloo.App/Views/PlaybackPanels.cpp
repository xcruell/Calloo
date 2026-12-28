#include "pch.h"
#include "Views/PlaybackPanels.h"

#include "Language/Texts.h"
#include "Slipway/Controls/SettingsCard.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Controls/SwitchButton.h"
#include "Slipway/Controls/ValueSlider.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Themes/Icons.h"

namespace calloo
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

constexpr double SpeedStep = 5;
constexpr double Percent = 100;
constexpr const wchar_t* PercentUnit = L"%";

StackPanel CreatePanel()
{
    StackPanel panel;
    panel.Width(slipway::ThemeResource<double>(L"PanelWidth"));
    return panel;
}

} // namespace

PlaybackPanels::PlaybackPanels(PlaybackViewModel& playback, LivePlaying& live, UserSettings& settings,
                               slipway::IconProvider& icons, slipway::ErrorReporter& errors, ColorOf colorOf)
    : m_playback{playback}, m_live{live}, m_settings{settings}, m_icons{icons}, m_errors{errors},
      m_colorOf{std::move(colorOf)}
{
}

UIElement PlaybackPanels::CreateSpeed() const
{
    const StackPanel panel = CreatePanel();
    const slipway::ValueSlider speed{
        {.name = CurrentTexts().speed(),
         .unit = PercentUnit,
         .factor = 1,
         .minimum = SlowestSpeed,
         .maximum = FastestSpeed,
         .step = SpeedStep,
         .read = [&playback = m_playback] { return playback.Active() ? playback.Active()->speed : Percent; },
         .write = [&playback =
                       m_playback](double value) { playback.SetSpeed(static_cast<int>(std::lround(value))); },
         .reset = [&playback = m_playback] { playback.SetSpeed(100); }},
        m_errors};
    panel.Children().Append(speed.Element());
    return panel;
}

std::function<void()> PlaybackPanels::Changing(std::function<void(Settings&)> change) const
{
    return [&playback = m_playback, &settings = m_settings, change = std::move(change)] {
        settings.Change(change);
        playback.ApplySettings();
    };
}

UIElement PlaybackPanels::CreateLoop() const
{
    const Texts& texts = CurrentTexts();
    const OpenSong& song = *m_playback.Active();
    const LoopSettings& settings = m_settings.Current().loop;
    const StackPanel panel = CreatePanel();
    panel.Children().Append(slipway::CreateSwitchButton(
        texts.loop(), song.isLooping, m_errors, [&playback = m_playback](bool) { playback.ToggleLoop(); }));
    const std::wstring hint =
        song.loop ? texts.loopMeasures(song.loop->first + 1, song.loop->last + 1) : texts.loopHint();
    panel.Children().Append(slipway::CreateText(hint, L"SettingsTextStyle"));
    panel.Children().Append(
        slipway::CreateSwitchButton(texts.getsFaster(), settings.getsFaster, m_errors, [this](bool isOn) {
            Changing([isOn](Settings& all) { all.loop.getsFaster = isOn; })();
        }));
    const auto add = [&](const wchar_t* name, int LoopSettings::* value, double least, double most,
                         double step) {
        const slipway::ValueSlider slider{
            {.name = name,
             .unit = PercentUnit,
             .factor = 1,
             .minimum = least,
             .maximum = most,
             .step = step,
             .read = [&all = m_settings, value] { return all.Current().loop.*value; },
             .write =
                 [this, value](double number) {
                     Changing([value, number](Settings& all) {
                         all.loop.*value = static_cast<int>(std::lround(number));
                     })();
                 },
             .reset = Changing([value](Settings& all) { all.loop.*value = LoopSettings{}.*value; })},
            m_errors};
        panel.Children().Append(slider.Element());
    };
    add(texts.speedStep(), &LoopSettings::speedStep, LoopSettings::SmallestStep, LoopSettings::LargestStep,
        1);
    add(texts.targetSpeed(), &LoopSettings::targetSpeed, SlowestSpeed, FastestSpeed, SpeedStep);
    return panel;
}

UIElement PlaybackPanels::CreateMetronome() const
{
    const Texts& texts = CurrentTexts();
    const MetronomeOptions& options = m_settings.Current().metronome;
    const StackPanel panel = CreatePanel();
    const auto addSwitch = [&](const wchar_t* name, bool MetronomeOptions::* value) {
        panel.Children().Append(
            slipway::CreateSwitchButton(name, options.*value, m_errors, [this, value](bool isOn) {
                Changing([value, isOn](Settings& all) { all.metronome.*value = isOn; })();
            }));
    };
    addSwitch(texts.metronome(), &MetronomeOptions::isOn);
    addSwitch(texts.countsIn(), &MetronomeOptions::countsIn);
    const slipway::ValueSlider volume{
        {.name = texts.volume(),
         .unit = PercentUnit,
         .factor = Percent,
         .minimum = 0,
         .maximum = 1,
         .step = SpeedStep,
         .read = [&all = m_settings] { return static_cast<double>(all.Current().metronome.volume); },
         .write =
             [this](double value) {
                 Changing([value](Settings& all) { all.metronome.volume = static_cast<float>(value); })();
             },
         .reset = Changing([](Settings& all) { all.metronome.volume = MetronomeOptions{}.volume; })},
        m_errors};
    panel.Children().Append(volume.Element());
    return panel;
}

UIElement PlaybackPanels::CreateParts() const
{
    StackPanel panel;
    for (size_t index = 0; index < m_playback.Active()->score->Piece().Parts().All().size(); ++index)
    {
        panel.Children().Append(CreatePart(index));
    }
    ScrollViewer view;
    view.MaxHeight(slipway::ThemeResource<double>(L"PartsPanelHeight"));
    view.Content(panel);
    return view;
}

void PlaybackPanels::AddMidiKeyboards(StackPanel const& panel) const
{
    const Texts& texts = CurrentTexts();
    const MidiInputState& devices = m_live.Devices();
    panel.Children().Append(slipway::CreateText(texts.midiKeyboard(), L"TopicNameStyle"));
    if (devices.names.empty())
    {
        slipway::AddHint(panel, texts.noMidiKeyboard());
        return;
    }
    if (devices.port == MidiPortState::InUse)
    {
        slipway::AddHint(panel, texts.midiInUse(devices.used));
    }
    // Only one of them can be on.
    const auto buttons = std::make_shared<std::vector<winrt::weak_ref<Primitives::ToggleButton>>>();
    for (const std::wstring& name : devices.names)
    {
        const size_t place = buttons->size();
        const auto button =
            slipway::CreateSwitchButton(winrt::hstring{name}, name == devices.used, m_errors,
                                        [&live = m_live, buttons, place, name](bool) {
                                            for (size_t index = 0; index < buttons->size(); ++index)
                                            {
                                                if (const auto other = (*buttons)[index].get())
                                                {
                                                    other.IsChecked(index == place);
                                                }
                                            }
                                            live.ChooseDevice(name);
                                        });
        buttons->push_back(button);
        panel.Children().Append(button);
    }
}

UIElement PlaybackPanels::CreateLive() const
{
    const Texts& texts = CurrentTexts();
    const StackPanel panel = CreatePanel();
    AddMidiKeyboards(panel);
    panel.Children().Append(
        slipway::CreateSwitchButton(texts.computerKeys(), m_live.UsesComputerKeys(), m_errors,
                                    [&live = m_live](bool isOn) { live.UseComputerKeys(isOn); }));
    slipway::AddHint(panel, texts.computerKeysHint());
    const slipway::ValueSlider octave{
        {.name = texts.octave(),
         .unit = L"",
         .factor = 1,
         .minimum = OnScreenKeyboard::LowestOctave,
         .maximum = OnScreenKeyboard::HighestOctave,
         .step = 1,
         .read = [&live = m_live] { return live.Keys().Octave(); },
         .write = [&live = m_live](double value) { live.SetOctave(static_cast<int>(std::lround(value))); },
         .reset = [&live = m_live] { live.SetOctave(LiveSettings{}.octave); }},
        m_errors};
    panel.Children().Append(octave.Element());
    return panel;
}

UIElement PlaybackPanels::CreatePart(size_t index) const
{
    const Texts& texts = CurrentTexts();
    const PartList& parts = m_playback.Active()->score->Piece().Parts();
    const Part& part = parts.All()[index];
    const std::wstring name = NameOfPart(parts, index);
    Shapes::Ellipse dot;
    dot.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"PartDotStyle"));
    // Drums keep an empty place, so that all names are in one line.
    if (part.voice != Part::NoColor)
    {
        dot.Fill(Media::SolidColorBrush{m_colorOf(part)});
    }
    const TextBlock text = slipway::CreateText(name, L"PartNameStyle");
    ToolTipService::SetToolTip(text, winrt::box_value(winrt::hstring{name}));
    StackPanel row;
    row.Orientation(Orientation::Horizontal);
    row.Spacing(slipway::ThemeResource<double>(L"PartSpacing"));
    row.Children().Append(dot);
    row.Children().Append(text);
    row.Children().Append(CreateSwitch(index, name, texts.hear(), Icon::Hear, &PartSwitches::silent, true));
    const Control see = CreateSwitch(index, name, texts.see(), Icon::See, &PartSwitches::hidden, true);
    // No key belongs to a drum, so there is nothing to see. It keeps its place, as the dot does.
    see.IsEnabled(!part.IsDrums());
    see.Opacity(part.IsDrums() ? 0 : 1);
    row.Children().Append(see);
    row.Children().Append(CreateSwitch(index, name, texts.alone(), Icon::Alone, &PartSwitches::alone, false));
    return row;
}

Control PlaybackPanels::CreateSwitch(size_t index, const std::wstring& part, const wchar_t* name,
                                     slipway::IconName icon, PartSet PartSwitches::* set,
                                     bool isInverted) const
{
    Primitives::ToggleButton button;
    button.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"ToolbarToggleStyle"));
    button.Content(slipway::CreateIcon(m_icons.Get(icon), L"ToolbarIconSize"));
    button.IsChecked((m_playback.Active()->switches.*set)[index] != isInverted);
    Automation::AutomationProperties::SetName(button, std::format(L"{}: {}", part, name));
    ToolTipService::SetToolTip(button, winrt::box_value(winrt::hstring{name}));
    button.Click([&playback = m_playback, &errors = m_errors, index, set,
                  isInverted](winrt::Windows::Foundation::IInspectable const& sender, auto&&) {
        errors.Guard(L"Parts", [&] {
            if (const OpenSong* song = playback.Active())
            {
                PartSwitches switches = song->switches;
                const bool isOn = sender.as<Primitives::ToggleButton>().IsChecked().Value();
                (switches.*set)[index] = isOn != isInverted;
                playback.SetSwitches(switches);
            }
        });
    });
    return button;
}

std::wstring NameOfPart(const PartList& parts, size_t index)
{
    const Texts& texts = CurrentTexts();
    const Part& part = parts.All()[index];
    if (part.IsDrums())
    {
        return texts.drums();
    }
    const std::wstring name = part.name.empty() ? texts.partNumber(part.track + 1) : part.name;
    const auto isSameTrack = [&part](const Part& other) { return other.track == part.track; };
    return std::ranges::count_if(parts.All(), isSameTrack) > 1 ? texts.partOnChannel(name, part.channel + 1)
                                                               : name;
}

} // namespace calloo

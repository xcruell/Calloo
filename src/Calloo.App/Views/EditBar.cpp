#include "pch.h"
#include "Views/EditBar.h"

#include "Editing/RangeFitter.h"
#include "Editing/Simplifier.h"
#include "Language/Texts.h"
#include "Slipway/Controls/SettingsCard.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Controls/SwitchButton.h"
#include "Slipway/Controls/ValueSlider.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Themes/Icons.h"
#include "Views/PlaybackPanels.h"

namespace calloo
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

constexpr const wchar_t* ErrorContext = L"Editor tools";

struct Keyboard
{
    int keyCount;
    const wchar_t* name;
    KeyRange range;
};

// The usual ones. They start where most makers let them start.
constexpr std::array Keyboards{Keyboard{25, L"25", {48, 72}},
                               Keyboard{37, L"37", {48, 84}},
                               Keyboard{49, L"49", {36, 84}},
                               Keyboard{61, L"61", {36, 96}},
                               Keyboard{73, L"73", {28, 100}},
                               Keyboard{76, L"76", {28, 103}},
                               Keyboard{88, L"88", {LowestPianoKey, HighestPianoKey}}};
// For the range that was marked in the editor.
constexpr int MarkedKeyCount = 0;
// For the one that was found by striking its first and its last key.
constexpr int DetectedKeyCount = -1;

template <typename Element> void UseStyle(Element const& element, const wchar_t* name)
{
    element.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(name));
}

StackPanel CreateStack(const wchar_t* title)
{
    StackPanel panel;
    panel.Width(slipway::ThemeResource<double>(L"EditPanelWidth"));
    panel.Children().Append(slipway::CreateText(title, L"TopicNameStyle"));
    return panel;
}

void Name(FrameworkElement const& element, const std::wstring& name)
{
    Automation::AutomationProperties::SetName(element, name);
    ToolTipService::SetToolTip(element, winrt::box_value(winrt::hstring{name}));
}

} // namespace

EditBar::EditBar(SongEditing& editing, slipway::IconProvider& icons, slipway::ErrorReporter& errors,
                 Actions actions)
    : m_editing{editing}, m_icons{icons}, m_errors{errors}, m_actions{std::move(actions)}
{
    const Texts& texts = CurrentTexts();
    m_bar.Orientation(Orientation::Horizontal);
    m_bar.Spacing(slipway::ThemeResource<double>(L"TransportOptionSpacing"));
    for (const Button& button : {m_undo, m_redo})
    {
        UseStyle(button, L"TransportOptionStyle");
        m_bar.Children().Append(button);
    }
    AddTool(texts.grid(), Icon::Lines, &EditBar::CreateGridPanel);
    AddTool(texts.changeNotes(), Icon::Notes, &EditBar::CreateNotesPanel);
    AddTool(texts.fitKeyboard(), Icon::Keyboard, &EditBar::CreateRangePanel);
    AddTool(texts.splitHands(), Icon::Hands, &EditBar::CreateHandsPanel);
    AddTool(texts.simplify(), Icon::Simplify, &EditBar::CreateSimplifyPanel);
    AddBrush(texts.paintLeft(), Icon::Back, Hand::Left);
    AddBrush(texts.paintRight(), Icon::Forward, Hand::Right);
    m_selection = slipway::CreateText({}, L"SpeedTextStyle");
    m_selection.Margin(slipway::ThemeResource<Thickness>(L"EditTextMargin"));
    m_bar.Children().Append(m_selection);
}

FrameworkElement EditBar::Element() const
{
    return m_bar;
}

const Button& EditBar::UndoButton() const noexcept
{
    return m_undo;
}

const Button& EditBar::RedoButton() const noexcept
{
    return m_redo;
}

void EditBar::Update()
{
    const size_t count = m_editing.Selection().size();
    m_selection.Text(count > 0 ? CurrentTexts().notesSelected(count)
                               : std::wstring{CurrentTexts().editHint()});
    m_undo.IsEnabled(m_editing.CanUndo());
    m_redo.IsEnabled(m_editing.CanRedo());
    for (const auto& [button, hand] : m_brushes)
    {
        button.IsEnabled(m_editing.TrackOf(hand).has_value());
    }
}

void EditBar::Played(uint8_t key)
{
    if (!m_isDetecting || !m_openPanel)
    {
        return;
    }
    const KeyRange struck = m_struckKeys.value_or(KeyRange{key, key});
    m_struckKeys = {std::min(struck.lowest, key), std::max(struck.highest, key)};
    // With less, nothing could be fitted to it.
    if (m_struckKeys->highest - m_struckKeys->lowest + 1 >= KeysPerOctave)
    {
        m_detectedKeys = m_struckKeys;
        m_keyCount = DetectedKeyCount;
        m_openPanel.Content(CreateRangePanel());
    }
}

void EditBar::AddTool(const wchar_t* name, slipway::IconName icon, CreatePanel create)
{
    Button button;
    UseStyle(button, L"TransportOptionStyle");
    button.Content(slipway::CreateIcon(m_icons.Get(icon), L"ToolbarIconSize"));
    Name(button, name);
    Flyout flyout;
    flyout.FlyoutPresenterStyle(
        slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"PanelFlyoutStyle"));
    flyout.Placement(Primitives::FlyoutPlacementMode::Top);
    flyout.Opening([this, create](winrt::Windows::Foundation::IInspectable const& sender, auto&&) {
        m_errors.Guard(ErrorContext, [&] {
            m_openPanel = sender.as<Flyout>();
            m_openPanel.Content((this->*create)());
        });
    });
    // Whatever was only tried is gone with the panel.
    flyout.Closed([this](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [&] {
            m_openPanel = nullptr;
            m_isDetecting = false;
            m_editing.EndTrying();
        });
    });
    button.Flyout(flyout);
    m_bar.Children().Append(button);
}

void EditBar::AddBrush(const wchar_t* name, slipway::IconName icon, Hand hand)
{
    ToggleButton button;
    UseStyle(button, L"TransportBrushStyle");
    button.Content(slipway::CreateIcon(m_icons.Get(icon), L"ToolbarIconSize"));
    Name(button, name);
    button.Click([this, hand](winrt::Windows::Foundation::IInspectable const& sender, auto&&) {
        m_errors.Guard(ErrorContext, [&] {
            const bool isOn = sender.as<ToggleButton>().IsChecked().Value();
            for (const auto& [other, otherHand] : m_brushes)
            {
                other.IsChecked(isOn && otherHand == hand);
            }
            m_actions.brush(isOn ? std::optional{hand} : std::nullopt);
        });
    });
    m_brushes.emplace_back(button, hand);
    m_bar.Children().Append(button);
}

UIElement EditBar::CreateGridPanel()
{
    const Texts& texts = CurrentTexts();
    const StackPanel panel = CreateStack(texts.grid());
    panel.Children().Append(
        slipway::CreateSwitchButton(texts.snap(), m_editing.Lines().isOn, m_errors,
                                    [this](bool isOn) { m_editing.Lines().isOn = isOn; }));
    std::vector<slipway::SettingChoice> choices;
    // The names are those of notes: a quarter note divided by three is a triplet.
    for (const auto& [name, parts] : std::initializer_list<std::pair<const wchar_t*, int>>{
             {L"1/4", 1}, {L"1/8", 2}, {L"1/8 T", 3}, {L"1/16", 4}, {L"1/16 T", 6}, {L"1/32", 8}})
    {
        choices.push_back({name, m_editing.Lines().partsOfQuarter == parts, [this, parts] {
                               m_editing.Lines().partsOfQuarter = parts;
                               m_actions.redraw();
                           }});
    }
    slipway::AddChoices(panel, texts.distance(), std::move(choices), m_errors);
    return panel;
}

UIElement EditBar::CreateNotesPanel()
{
    const Texts& texts = CurrentTexts();
    const StackPanel panel = CreateStack(texts.changeNotes());
    if (m_editing.Selection().empty())
    {
        slipway::AddHint(panel, texts.editHint());
        AddPartChoice(panel);
        return panel;
    }
    for (const auto& [name, semitones] :
         {std::pair{texts.octaveUp(), KeysPerOctave}, std::pair{texts.semitoneUp(), 1},
          std::pair{texts.semitoneDown(), -1}, std::pair{texts.octaveDown(), -KeysPerOctave}})
    {
        slipway::AddButton(panel, name, m_errors,
                           [this, semitones] { m_editing.TransposeSelection(semitones); });
    }
    slipway::AddButton(panel, texts.straighten(), m_errors, [this] { m_editing.StraightenSelection(); });
    const slipway::ValueSlider velocity{
        {.name = texts.velocity(),
         .unit = L"",
         .factor = 1,
         .minimum = 1,
         .maximum = 127,
         .step = 1,
         .read =
             [this] {
                 double sum = 0;
                 for (const Note& note : m_editing.Selection())
                 {
                     sum += note.velocity;
                 }
                 return std::round(sum /
                                   static_cast<double>(std::max<size_t>(m_editing.Selection().size(), 1)));
             },
         .write = [this](double value) { m_velocity = static_cast<uint8_t>(value); },
         .reset = [this] { m_velocity.reset(); }},
        m_errors};
    panel.Children().Append(velocity.Element());
    slipway::AddButton(panel, texts.useVelocity(), m_errors, [this] {
        if (m_velocity && !m_editing.Selection().empty())
        {
            m_editing.Apply(SetVelocity(m_editing.Selection(), *m_velocity));
        }
    });
    return panel;
}

void EditBar::AddPartChoice(StackPanel const& panel)
{
    const auto add = [this](StackPanel const& list, const std::wstring& name, std::function<void()> select) {
        slipway::AddButton(list, name.c_str(), m_errors, [this, select = std::move(select)] {
            select();
            Update();
            m_actions.redraw();
            // The panel then offers what can be done with them.
            m_openPanel.Content(CreateNotesPanel());
        });
    };
    add(panel, CurrentTexts().selectAll(), [this] { m_editing.SelectAll(); });
    StackPanel list;
    const PartList& parts = m_editing.Piece().Parts();
    for (size_t index = 0; index < parts.All().size(); ++index)
    {
        add(list, NameOfPart(parts, index), [this, index] { m_editing.SelectPart(index); });
    }
    ScrollViewer view;
    view.MaxHeight(slipway::ThemeResource<double>(L"EditListHeight"));
    view.Content(list);
    panel.Children().Append(view);
}

std::function<void()> EditBar::AddProposal(StackPanel const& panel, std::function<Proposal()> propose)
{
    struct State
    {
        Proposal proposal;
        bool isTried{};
    };
    const auto state = std::make_shared<State>();
    const TextBlock summary = slipway::CreateText({}, L"SettingsTextStyle");
    const auto update = [this, state, summary, propose = std::move(propose)] {
        m_editing.EndTrying();
        state->proposal = propose();
        summary.Text(state->proposal.summary);
        if (state->isTried)
        {
            m_editing.Try(state->proposal.changed.content);
        }
    };
    panel.Children().Append(summary);
    panel.Children().Append(
        slipway::CreateSwitchButton(CurrentTexts().tryOut(), false, m_errors, [state, update](bool isOn) {
            state->isTried = isOn;
            update();
        }));
    slipway::AddButton(panel, CurrentTexts().apply(), m_errors, [this, state] {
        // Closing the panel ends what was tried, so the change comes first.
        m_editing.Apply(state->proposal.changed.content, state->proposal.changed.added);
        if (m_openPanel)
        {
            m_openPanel.Hide();
        }
    });
    update();
    return update;
}

EditBar::Proposal EditBar::ProposeRange(KeyRange range) const
{
    const Song& song = m_editing.Piece();
    const NoteChange change = FitToRange(song, range);
    Proposal proposal{.changed = ApplyChange(song, change)};
    proposal.summary = change.removed.empty()
                           ? std::wstring{CurrentTexts().allFit()}
                           : CurrentTexts().notesMove(change.removed.size(), proposal.changed.met);
    return proposal;
}

UIElement EditBar::CreateRangePanel()
{
    const Texts& texts = CurrentTexts();
    const StackPanel panel = CreateStack(texts.fitKeyboard());
    const std::optional<KeyRange> marked = m_actions.markedKeys();
    const bool canUseMarked = marked && marked->highest - marked->lowest + 1 >= KeysPerOctave;
    if (m_keyCount == MarkedKeyCount && !canUseMarked)
    {
        m_keyCount = 61;
    }
    const auto update = std::make_shared<std::function<void()>>();
    std::vector<slipway::SettingChoice> choices;
    const auto add = [&](const wchar_t* name, int count) {
        choices.push_back({name, m_keyCount == count, [this, update, count] {
                               m_keyCount = count;
                               (*update)();
                           }});
    };
    for (const Keyboard& keyboard : Keyboards)
    {
        add(keyboard.name, keyboard.keyCount);
    }
    if (canUseMarked)
    {
        add(texts.markedKeys(), MarkedKeyCount);
    }
    if (m_detectedKeys)
    {
        add(texts.detectedKeys(), DetectedKeyCount);
    }
    slipway::AddChoices(panel, texts.keysOfKeyboard(), std::move(choices), m_errors);
    slipway::AddHint(panel, m_isDetecting ? texts.detectKeysHint() : texts.markedKeysHint());
    slipway::AddButton(panel, texts.detectKeys(), m_errors, [this] {
        m_isDetecting = true;
        m_struckKeys.reset();
        m_openPanel.Content(CreateRangePanel());
    });
    *update = AddProposal(panel, [this, marked] {
        if (m_keyCount == DetectedKeyCount)
        {
            return ProposeRange(m_detectedKeys.value());
        }
        const auto keyboard = std::ranges::find(Keyboards, m_keyCount, &Keyboard::keyCount);
        return ProposeRange(keyboard == Keyboards.end() ? marked.value() : keyboard->range);
    });
    return panel;
}

EditBar::Proposal EditBar::ProposeHands() const
{
    const Texts& texts = CurrentTexts();
    const Song& song = m_editing.Piece();
    const std::vector<HandChoice> choices = SuggestHands(song);
    Proposal proposal;
    proposal.changed.content = SplitIntoHands(song, choices, texts.rightHand(), texts.leftHand());
    size_t left = 0;
    size_t uncertain = 0;
    const auto rightTrack = static_cast<uint16_t>(song.Content().tracks.size());
    for (const HandChoice& choice : choices)
    {
        const bool isLeft = choice.hand == Hand::Left;
        left += isLeft ? 1 : 0;
        if (choice.isUncertain)
        {
            ++uncertain;
            Note note = choice.note;
            note.track = static_cast<uint16_t>(rightTrack + (isLeft ? 1 : 0));
            proposal.changed.added.push_back(note);
        }
    }
    proposal.summary = texts.handsFound(left, choices.size() - left, uncertain);
    return proposal;
}

UIElement EditBar::CreateHandsPanel()
{
    const StackPanel panel = CreateStack(CurrentTexts().splitHands());
    slipway::AddHint(panel, CurrentTexts().splitHandsHint());
    static_cast<void>(AddProposal(panel, [this] { return ProposeHands(); }));
    return panel;
}

EditBar::Proposal EditBar::ProposeSimplified(int strength) const
{
    const Song& song = m_editing.Piece();
    const NoteChange change = Simplify(song, strength);
    return {.changed = ApplyChange(song, change),
            .summary = CurrentTexts().notesGo(change.removed.size(), song.Notes().size())};
}

UIElement EditBar::CreateSimplifyPanel()
{
    const Texts& texts = CurrentTexts();
    const StackPanel panel = CreateStack(texts.simplify());
    const auto update = std::make_shared<std::function<void()>>();
    std::vector<slipway::SettingChoice> choices;
    for (const auto& [strength, name] : {std::pair{1, texts.onlyDoubles()}, std::pair{2, texts.fourNotes()},
                                         std::pair{3, texts.threeNotes()}, std::pair{4, texts.twoNotes()}})
    {
        choices.push_back({name, m_strength == strength, [this, update, strength = strength] {
                               m_strength = strength;
                               (*update)();
                           }});
    }
    slipway::AddChoices(panel, texts.mostInChord(), std::move(choices), m_errors);
    *update = AddProposal(panel, [this] { return ProposeSimplified(m_strength); });
    return panel;
}

} // namespace calloo

#include "pch.h"
#include "Views/NewSongDialog.h"

#include "Language/Texts.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Controls/SettingsCard.h"
#include "Slipway/Controls/ValueSlider.h"
#include "Slipway/Themes/ThemeResource.h"

namespace calloo
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

void AskForNewSong(FrameworkElement const& owner, std::function<void(const NewSong& options)> create,
                   slipway::DialogQueue& dialogs, slipway::ErrorReporter& errors)
{
    const Texts& texts = CurrentTexts();
    const auto options = std::make_shared<NewSong>();
    StackPanel panel;
    panel.Width(slipway::ThemeResource<double>(L"PanelWidth"));
    slipway::AddHint(panel, texts.newSongHint());
    const slipway::ValueSlider tempo{
        {.name = texts.quartersPerMinute(),
         .unit = L"",
         .factor = 1,
         .minimum = SlowestTempo,
         .maximum = FastestTempo,
         .step = 1,
         .read = [options] { return options->tempo; },
         .write = [options](double value) { options->tempo = static_cast<int>(std::lround(value)); },
         .reset = [options] { options->tempo = NewSong{}.tempo; }},
        errors};
    panel.Children().Append(tempo.Element());
    std::vector<slipway::SettingChoice> meters;
    for (const auto& [name, beats, unitPower] : std::initializer_list<std::tuple<const wchar_t*, int, int>>{
             {L"4/4", 4, 2}, {L"3/4", 3, 2}, {L"2/4", 2, 2}, {L"6/8", 6, 3}})
    {
        const bool isChosen = options->beats == beats && options->unitPower == unitPower;
        meters.push_back({name, isChosen, [options, beats, unitPower] {
                              options->beats = beats;
                              options->unitPower = unitPower;
                          }});
    }
    slipway::AddChoices(panel, texts.meter(), std::move(meters), errors);
    const auto dialog = slipway::BuildDialog(owner, texts.newSong(), panel);
    dialog.PrimaryButtonText(slipway::CurrentTexts().letsGo());
    dialog.CloseButtonText(slipway::CurrentTexts().cancel());
    slipway::ShowForm(
        dialog, [] { return true; }, [options, create = std::move(create)] { create(*options); }, dialogs,
        errors);
}

} // namespace calloo

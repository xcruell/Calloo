#pragma once

#include "Recording/Recorder.h"
#include "Slipway/Controls/Dialog.h"

namespace calloo
{

// Asks for the tempo and the meter of an empty song. create runs unless the user cancels.
void AskForNewSong(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner,
                   std::function<void(const NewSong& options)> create, slipway::DialogQueue& dialogs,
                   slipway::ErrorReporter& errors);

} // namespace calloo

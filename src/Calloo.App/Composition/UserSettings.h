#pragma once

#include "Display/NoteNames.h"
#include "Live/OnScreenKeyboard.h"
#include "Playback/Sequencer.h"
#include "Practice/PracticeSession.h"
#include "ProgramVersion.h"
#include "Slipway.Core/Settings/SettingsFile.h"
#include "Slipway/Composition/UserSettings.h"

namespace calloo
{

// The only place with the name of the program.
inline constexpr slipway::ProgramIdentity Identity{L"Calloo", L"xcruell/Calloo"};

inline constexpr const wchar_t* Version = L"" CALLOO_VERSION_TEXT;

enum class NoteColoring
{
    ByPart,
    ByHand,
};

struct StageSettings
{
    static constexpr double SlowestFall = 0.5;
    static constexpr double FastestFall = 3;
    // In milliseconds.
    static constexpr double LeastDelay = -100;
    static constexpr double MostDelay = 500;

    NoteColoring coloring{NoteColoring::ByPart};
    // Otherwise only those that the song needs.
    bool showsAllKeys{};
    double fallSpeed{1};
    bool namesKeys{};
    bool namesNotes{};
    // Without a choice, as the language of the program does.
    std::optional<NoteNaming> naming;
    bool glows{true};
    // How much later than its picture the sound arrives, for example with Bluetooth headphones.
    double soundDelay{};

    [[nodiscard]] NoteNaming Naming() const noexcept;
};

struct LoopSettings
{
    static constexpr int SmallestStep = 1;
    static constexpr int LargestStep = 25;

    bool getsFaster{};
    int speedStep{5};
    int targetSpeed{100};
};

struct LiveSettings
{
    // Empty for the first one that is connected.
    std::wstring midiKeyboard;
    // Where the computer keys start.
    int octave{3};
};

struct Settings
{
    slipway::Settings shared;
    StageSettings stage;
    LoopSettings loop;
    MetronomeOptions metronome;
    LiveSettings live;
    PracticeOptions practice;
    // Empty for the piano that Calloo brings along.
    std::wstring soundFont;
};

class SettingsStore
{
public:
    [[nodiscard]] slipway::Result<Settings> Load() const;
    [[nodiscard]] std::optional<slipway::FileError> Save(const Settings& settings,
                                                         const Settings* previous) const;

private:
    slipway::SettingsFile m_file{slipway::SettingsFilePath(Identity), Identity};
};

using UserSettings = slipway::StoredSettings<SettingsStore, Settings>;

} // namespace calloo

#include "pch.h"
#include "Composition/UserSettings.h"

#include "Slipway.Core/Language/Language.h"

namespace calloo
{

namespace
{

using ABI::Windows::Data::Json::IJsonObject;

constexpr std::pair<NoteColoring, const wchar_t*> ColoringNames[]{{NoteColoring::ByPart, L"track"},
                                                                  {NoteColoring::ByHand, L"hand"}};
constexpr std::pair<NoteNaming, const wchar_t*> NamingNames[]{{NoteNaming::International, L"international"},
                                                              {NoteNaming::German, L"german"}};

void ReadFlagInto(IJsonObject* object, const wchar_t* name, bool& value)
{
    value = slipway::ReadFlag(object, name).value_or(value);
}

// Whatever somebody has written into the file, the value stays within its limits.
template <typename Value>
void ReadNumberInto(IJsonObject* object, const wchar_t* name, Value least, Value most, Value& value)
{
    if (const std::optional<double> number = slipway::ReadNumber(object, name))
    {
        value =
            static_cast<Value>(std::clamp(*number, static_cast<double>(least), static_cast<double>(most)));
    }
}

void ReadStage(IJsonObject* object, StageSettings& stage)
{
    slipway::ReadChoice(object, L"noteColors", ColoringNames, stage.coloring);
    ReadFlagInto(object, L"allKeys", stage.showsAllKeys);
    ReadNumberInto(object, L"fallSpeed", StageSettings::SlowestFall, StageSettings::FastestFall,
                   stage.fallSpeed);
    ReadFlagInto(object, L"namesOnKeys", stage.namesKeys);
    ReadFlagInto(object, L"namesOnNotes", stage.namesNotes);
    if (slipway::HasEntry(object, L"noteNames"))
    {
        NoteNaming naming = stage.Naming();
        slipway::ReadChoice(object, L"noteNames", NamingNames, naming);
        stage.naming = naming;
    }
    ReadFlagInto(object, L"glow", stage.glows);
    ReadNumberInto(object, L"soundDelay", StageSettings::LeastDelay, StageSettings::MostDelay,
                   stage.soundDelay);
}

slipway::JsonObject WriteStage(const StageSettings& stage)
{
    const slipway::JsonObject object = slipway::CreateJsonObject();
    slipway::WriteChoice(object.get(), L"noteColors", ColoringNames, stage.coloring);
    slipway::WriteFlag(object.get(), L"allKeys", stage.showsAllKeys);
    slipway::WriteNumber(object.get(), L"fallSpeed", stage.fallSpeed);
    slipway::WriteFlag(object.get(), L"namesOnKeys", stage.namesKeys);
    slipway::WriteFlag(object.get(), L"namesOnNotes", stage.namesNotes);
    if (stage.naming)
    {
        slipway::WriteChoice(object.get(), L"noteNames", NamingNames, *stage.naming);
    }
    slipway::WriteFlag(object.get(), L"glow", stage.glows);
    slipway::WriteNumber(object.get(), L"soundDelay", stage.soundDelay);
    return object;
}

void ReadLoop(IJsonObject* object, LoopSettings& loop)
{
    ReadFlagInto(object, L"getsFaster", loop.getsFaster);
    ReadNumberInto(object, L"speedStep", LoopSettings::SmallestStep, LoopSettings::LargestStep,
                   loop.speedStep);
    ReadNumberInto(object, L"targetSpeed", SlowestSpeed, FastestSpeed, loop.targetSpeed);
}

slipway::JsonObject WriteLoop(const LoopSettings& loop)
{
    const slipway::JsonObject object = slipway::CreateJsonObject();
    slipway::WriteFlag(object.get(), L"getsFaster", loop.getsFaster);
    slipway::WriteNumber(object.get(), L"speedStep", loop.speedStep);
    slipway::WriteNumber(object.get(), L"targetSpeed", loop.targetSpeed);
    return object;
}

void ReadMetronome(IJsonObject* object, MetronomeOptions& metronome)
{
    ReadFlagInto(object, L"isOn", metronome.isOn);
    ReadFlagInto(object, L"countsIn", metronome.countsIn);
    ReadNumberInto(object, L"volume", 0.0f, 1.0f, metronome.volume);
}

slipway::JsonObject WriteMetronome(const MetronomeOptions& metronome)
{
    const slipway::JsonObject object = slipway::CreateJsonObject();
    slipway::WriteFlag(object.get(), L"isOn", metronome.isOn);
    slipway::WriteFlag(object.get(), L"countsIn", metronome.countsIn);
    slipway::WriteNumber(object.get(), L"volume", metronome.volume);
    return object;
}

void ReadLive(IJsonObject* object, LiveSettings& live)
{
    live.midiKeyboard = slipway::ReadText(object, L"midiKeyboard");
    ReadNumberInto(object, L"octave", OnScreenKeyboard::LowestOctave, OnScreenKeyboard::HighestOctave,
                   live.octave);
}

slipway::JsonObject WriteLive(const LiveSettings& live)
{
    const slipway::JsonObject object = slipway::CreateJsonObject();
    slipway::WriteText(object.get(), L"midiKeyboard", live.midiKeyboard);
    slipway::WriteNumber(object.get(), L"octave", live.octave);
    return object;
}

void ReadPractice(IJsonObject* object, PracticeOptions& practice)
{
    ReadFlagInto(object, L"waits", practice.waits);
    ReadNumberInto(object, L"window", PracticeOptions::NarrowestWindow, PracticeOptions::WidestWindow,
                   practice.window);
}

slipway::JsonObject WritePractice(const PracticeOptions& practice)
{
    const slipway::JsonObject object = slipway::CreateJsonObject();
    slipway::WriteFlag(object.get(), L"waits", practice.waits);
    slipway::WriteNumber(object.get(), L"window", practice.window);
    return object;
}

slipway::JsonObject CreateEntries(const Settings& settings)
{
    const slipway::JsonObject object = slipway::CreateJsonObject();
    slipway::WriteSettings(object.get(), settings.shared);
    slipway::WriteChild(object.get(), L"stage", WriteStage(settings.stage));
    slipway::WriteChild(object.get(), L"loop", WriteLoop(settings.loop));
    slipway::WriteChild(object.get(), L"metronome", WriteMetronome(settings.metronome));
    slipway::WriteChild(object.get(), L"live", WriteLive(settings.live));
    slipway::WriteChild(object.get(), L"practice", WritePractice(settings.practice));
    slipway::WriteText(object.get(), L"soundFont", settings.soundFont);
    return object;
}

template <typename Value>
void ReadPart(IJsonObject* object, const wchar_t* name, void (*read)(IJsonObject*, Value&), Value& value)
{
    if (const slipway::JsonObject part = slipway::ReadChild(object, name))
    {
        read(part.get(), value);
    }
}

} // namespace

NoteNaming StageSettings::Naming() const noexcept
{
    const bool isGerman = slipway::CurrentLanguage().id == slipway::LanguageId::German;
    return naming.value_or(isGerman ? NoteNaming::German : NoteNaming::International);
}

slipway::Result<Settings> SettingsStore::Load() const
{
    const slipway::Result<slipway::JsonObject> object = m_file.Load();
    if (!object.HasValue())
    {
        return object.Error();
    }
    Settings settings;
    settings.shared.isFirstStart = !object.Value();
    if (IJsonObject* const entries = object.Value().get())
    {
        slipway::ReadSettings(entries, settings.shared);
        ReadPart(entries, L"stage", ReadStage, settings.stage);
        ReadPart(entries, L"loop", ReadLoop, settings.loop);
        ReadPart(entries, L"metronome", ReadMetronome, settings.metronome);
        ReadPart(entries, L"live", ReadLive, settings.live);
        ReadPart(entries, L"practice", ReadPractice, settings.practice);
        settings.soundFont = slipway::ReadText(entries, L"soundFont");
    }
    return settings;
}

std::optional<slipway::FileError> SettingsStore::Save(const Settings& settings,
                                                      const Settings* previous) const
{
    return m_file.Save(CreateEntries(settings), previous ? CreateEntries(*previous) : nullptr,
                       slipway::OptionalSettingNames());
}

} // namespace calloo

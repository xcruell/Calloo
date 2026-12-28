#pragma once

#include "Editing/SongEditor.h"
#include "Midi/MidiCopy.h"
#include "Midi/SongShape.h"
#include "Playback/PartSwitches.h"
#include "Playback/Score.h"

namespace calloo
{

// Both are part of it.
struct MeasureRange
{
    int64_t first{};
    int64_t last{};

    [[nodiscard]] bool operator==(const MeasureRange&) const = default;
};

// Where a copy of a recording lies. Only the thread that writes it reads and sets the path.
using BackupPath = std::shared_ptr<std::wstring>;

// A song in a tab, with everything about it that has to be worked out only once.
struct OpenSong
{
    static constexpr size_t DensityParts = 240;

    enum class Origin
    {
        File,
        // Comes with the program, or is new and still empty. Saving it asks for a place.
        Program,
        // A recording that no file of the user contains yet.
        Unsaved,
    };

    OpenSong(std::wstring filePath, SongRef song, Origin from);

    std::wstring path;
    std::wstring name;
    Origin origin;
    // What its file will contain.
    SongEditor editor;
    // What is heard and seen. Differs from the editor while the user tries a change.
    std::shared_ptr<const Score> score;
    KeyRange keys;
    std::vector<float> density;
    // Where it goes on when its tab becomes active again.
    int64_t time{};
    // In percent. A loop may change it as well.
    int speed{100};
    // Stays when the loop is turned off.
    std::optional<MeasureRange> loop;
    bool isLooping{};
    PartSwitches switches;
    // Sorted. All of them are in the score.
    std::vector<Note> selection;
    // Where it was saved since it was opened.
    std::optional<SavedMidi> copy;
    bool isSaving{};
    // Of recordings that are not saved yet.
    std::vector<BackupPath> backups;

    // Shows another state of the same song. What was set for a part stays with it.
    void Show(const SongRef& song);
    // The end of the song belongs to its last measure and does not begin another one.
    [[nodiscard]] int64_t MeasureAt(int64_t anyTime) const;
};

using OpenSongRef = std::shared_ptr<OpenSong>;

} // namespace calloo

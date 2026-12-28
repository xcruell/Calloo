#pragma once

#include "Editing/HandSplitter.h"
#include "Editing/NoteActions.h"
#include "Slipway/Controls/Notices.h"
#include "ViewModels/PlaybackViewModel.h"

namespace calloo
{

// What the user changes in the active song. Every action is one step that can be undone.
// Use it only on the UI thread.
class SongEditing
{
public:
    SongEditing(PlaybackViewModel& playback, slipway::Notices& notices);

    // Whether the editor takes the place of the falling notes.
    [[nodiscard]] bool IsOpen() const noexcept;
    void Toggle();

    // These need an active song.
    [[nodiscard]] const Song& Piece() const;
    [[nodiscard]] const std::vector<Note>& Selection() const;
    void Select(std::vector<Note> notes);
    void SelectAll();
    void SelectPart(size_t part);
    // The ticks that are marked as a loop, or the whole song.
    [[nodiscard]] std::pair<int64_t, int64_t> MarkedTicks() const;

    // What was added is selected afterwards.
    void Apply(const NoteChange& change);
    void Apply(SongContent content, std::vector<Note> selection);
    // Says why if it does not work for all of them.
    void TransposeSelection(int semitones);
    // By lines of the grid.
    void MoveSelection(int lines);
    void DeleteSelection();
    // Onto the lines of the grid.
    void StraightenSelection();
    // The track where a hand plays, if the song has one.
    [[nodiscard]] std::optional<uint16_t> TrackOf(Hand hand) const;

    [[nodiscard]] bool CanUndo() const;
    [[nodiscard]] bool CanRedo() const;
    void Undo();
    void Redo();

    // Shows and plays a change without making it. Another action ends it.
    void Try(SongContent content);
    void EndTrying();

    // How far a step in time goes, in parts of a quarter note.
    struct Grid
    {
        int partsOfQuarter{4};
        bool isOn{true};
    };
    [[nodiscard]] Grid& Lines() noexcept;
    [[nodiscard]] int64_t LineDistance() const;

private:
    [[nodiscard]] OpenSong& Active() const;
    void ShowEditor();

    PlaybackViewModel& m_playback;
    slipway::Notices& m_notices;
    bool m_isOpen{};
    Grid m_grid;
};

} // namespace calloo

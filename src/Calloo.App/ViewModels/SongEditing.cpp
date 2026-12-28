#include "pch.h"
#include "ViewModels/SongEditing.h"

#include "Language/Texts.h"

namespace calloo
{

SongEditing::SongEditing(PlaybackViewModel& playback, slipway::Notices& notices)
    : m_playback{playback}, m_notices{notices}
{
}

bool SongEditing::IsOpen() const noexcept
{
    return m_isOpen;
}

void SongEditing::Toggle()
{
    m_isOpen = !m_isOpen;
}

OpenSong& SongEditing::Active() const
{
    return *m_playback.ActiveRef();
}

const Song& SongEditing::Piece() const
{
    return Active().score->Piece();
}

const std::vector<Note>& SongEditing::Selection() const
{
    return Active().selection;
}

void SongEditing::Select(std::vector<Note> notes)
{
    std::ranges::sort(notes);
    Active().selection = std::move(notes);
}

void SongEditing::SelectAll()
{
    EndTrying();
    Select(Piece().Notes());
}

void SongEditing::SelectPart(size_t part)
{
    EndTrying();
    std::vector<Note> notes = Piece().Notes();
    std::erase_if(notes, [&](const Note& note) { return Piece().Parts().IndexOf(note) != part; });
    Select(std::move(notes));
}

std::pair<int64_t, int64_t> SongEditing::MarkedTicks() const
{
    const OpenSong& song = Active();
    if (!song.isLooping || !song.loop)
    {
        return {0, INT64_MAX};
    }
    const MeterMap& meter = Piece().Meter();
    return {meter.StartOf(song.loop->first), meter.StartOf(song.loop->last + 1)};
}

void SongEditing::Apply(const NoteChange& change)
{
    EndTrying();
    ChangedSong changed = ApplyChange(Piece(), change);
    if (changed.met > 0)
    {
        m_notices.Show(CurrentTexts().notesMet(changed.met));
    }
    Apply(std::move(changed.content), std::move(changed.added));
}

void SongEditing::Apply(SongContent content, std::vector<Note> selection)
{
    Active().editor.Change(std::move(content));
    // Before the views show it.
    Select(std::move(selection));
    ShowEditor();
}

void SongEditing::TransposeSelection(int semitones)
{
    const std::vector<Note> notes = WithoutDrums(Selection());
    if (!CanTranspose(notes, semitones))
    {
        m_notices.Show(CurrentTexts().noSuchKeys());
        return;
    }
    const bool hasDrums = notes.size() < Selection().size();
    Apply(Transpose(notes, semitones));
    if (hasDrums)
    {
        m_notices.Show(CurrentTexts().drumsStay());
    }
}

void SongEditing::MoveSelection(int lines)
{
    Apply(calloo::Move(Selection(), lines * LineDistance(), 0));
}

void SongEditing::DeleteSelection()
{
    Apply({.removed = Selection()});
}

void SongEditing::StraightenSelection()
{
    Apply(Straighten(Piece().Meter(), Selection(), LineDistance()));
}

std::optional<uint16_t> SongEditing::TrackOf(Hand hand) const
{
    const std::vector<Part>& parts = Piece().Parts().All();
    const auto found = std::ranges::find(parts, hand == Hand::Left ? 1 : 0, &Part::hand);
    return found == parts.end() ? std::nullopt : std::optional{found->track};
}

bool SongEditing::CanUndo() const
{
    return m_playback.Active() && Active().editor.CanUndo();
}

bool SongEditing::CanRedo() const
{
    return m_playback.Active() && Active().editor.CanRedo();
}

void SongEditing::Undo()
{
    Active().editor.Undo();
    ShowEditor();
}

void SongEditing::Redo()
{
    Active().editor.Redo();
    ShowEditor();
}

void SongEditing::Try(SongContent content)
{
    Active().selection.clear();
    m_playback.ShowState(std::make_shared<const Song>(std::move(content)));
}

void SongEditing::EndTrying()
{
    if (m_playback.Active() && &Piece() != Active().editor.Current().get())
    {
        ShowEditor();
    }
}

SongEditing::Grid& SongEditing::Lines() noexcept
{
    return m_grid;
}

int64_t SongEditing::LineDistance() const
{
    const auto [beats, length] = Piece().Meter().SizeAt(0);
    // A measure of 6/8 has beats that are shorter than a quarter note, and files with other ticks have none.
    const uint16_t division = Piece().Content().division;
    const int64_t quarter = division & 0x8000 ? length / std::max(beats, 1) : division;
    return std::max<int64_t>(quarter / m_grid.partsOfQuarter, 1);
}

void SongEditing::ShowEditor()
{
    OpenSong& song = Active();
    const SongRef& current = song.editor.Current();
    // What is still the same stays selected.
    std::erase_if(song.selection, [&current](const Note& note) {
        const std::vector<Note>& notes = current->Notes();
        const auto same = std::ranges::equal_range(notes, note.startTick, {}, &Note::startTick);
        return std::ranges::find(same, note) == same.end();
    });
    m_playback.ShowState(current);
}

} // namespace calloo

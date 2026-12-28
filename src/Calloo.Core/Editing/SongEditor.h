#pragma once

#include <optional>
#include <vector>

#include "Editing/ContentDifference.h"

namespace calloo
{

// A song that is being changed, with every step back to its start.
class SongEditor
{
public:
    // Something that no file contains yet is not saved.
    explicit SongEditor(SongRef song, bool isSaved = true);

    [[nodiscard]] const SongRef& Current() const noexcept;
    // One step, however much it changes. None if everything stays the same.
    void Change(SongContent content);
    [[nodiscard]] bool CanUndo() const noexcept;
    [[nodiscard]] bool CanRedo() const noexcept;
    void Undo();
    void Redo();
    // Whether something would be lost without saving. Undoing everything since then counts as saved.
    [[nodiscard]] bool HasUnsavedChanges() const noexcept;
    // The state that was saved, which may be an older one: saving takes a while.
    void WasSaved(const SongRef& song) noexcept;

private:
    SongRef m_current;
    std::vector<ContentDifference> m_steps;
    // How many of them are done. The rest can be redone.
    size_t m_done{};
    // At which of them the song is as in its file. None if there is no way back to it.
    std::optional<size_t> m_saved;
};

} // namespace calloo

#include "Editing/SongEditor.h"

#include <wil/result.h>

namespace calloo
{

SongEditor::SongEditor(SongRef song, bool isSaved)
    : m_current{std::move(song)}, m_saved{isSaved ? std::optional<size_t>{0} : std::nullopt}
{
}

const SongRef& SongEditor::Current() const noexcept
{
    return m_current;
}

void SongEditor::Change(SongContent content)
{
    ContentDifference step{m_current->Content(), content};
    if (step.IsEmpty())
    {
        return;
    }
    SongRef changed = std::make_shared<const Song>(std::move(content));
    m_steps.erase(m_steps.begin() + static_cast<ptrdiff_t>(m_done), m_steps.end());
    m_steps.push_back(std::move(step));
    if (m_saved && *m_saved > m_done)
    {
        m_saved.reset();
    }
    ++m_done;
    m_current = std::move(changed);
}

bool SongEditor::CanUndo() const noexcept
{
    return m_done > 0;
}

bool SongEditor::CanRedo() const noexcept
{
    return m_done < m_steps.size();
}

void SongEditor::Undo()
{
    FAIL_FAST_IF(!CanUndo());
    SongContent content = m_current->Content();
    m_steps[m_done - 1].Undo(content);
    m_current = std::make_shared<const Song>(std::move(content));
    --m_done;
}

void SongEditor::Redo()
{
    FAIL_FAST_IF(!CanRedo());
    SongContent content = m_current->Content();
    m_steps[m_done].Redo(content);
    m_current = std::make_shared<const Song>(std::move(content));
    ++m_done;
}

bool SongEditor::HasUnsavedChanges() const noexcept
{
    return m_saved != m_done;
}

void SongEditor::WasSaved(const SongRef& song) noexcept
{
    if (song == m_current)
    {
        m_saved = m_done;
    }
}

} // namespace calloo

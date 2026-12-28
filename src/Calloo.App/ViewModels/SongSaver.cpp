#include "pch.h"
#include "ViewModels/SongSaver.h"

#include "Language/Texts.h"
#include "Slipway.Core/Domain/FolderPath.h"

namespace calloo
{

namespace
{

using Outcome = slipway::Result<SavedMidi>;

// An exception waits for the UI thread, like in PlaybackViewModel.
std::shared_future<Outcome> SaveHere(const SongContent& content, const std::wstring& original,
                                     const std::optional<std::wstring>& path,
                                     const std::optional<slipway::FileStamp>& expected)
{
    std::packaged_task<Outcome()> task{
        [&] { return path ? SaveMidi(content, *path, expected) : SaveMidiCopy(content, original); }};
    auto outcome = task.get_future().share();
    task();
    return outcome;
}

} // namespace

SongSaver::SongSaver(slipway::Notices& notices, slipway::ErrorReporter& errors)
    : m_notices{notices}, m_errors{errors}
{
}

void SongSaver::Connect(ChoosePath choosePath, std::function<void()> saved)
{
    m_saved = std::move(saved);
    m_choosePath = std::move(choosePath);
}

void SongSaver::SaveCopy(const OpenSongRef& song, std::function<void()> then)
{
    if (song->origin != OpenSong::Origin::File && !song->copy)
    {
        // There is no folder of the user yet.
        SaveAs(song, std::move(then));
        return;
    }
    if (song->copy)
    {
        Save(song, song->copy->path, song->copy->file.stamp, std::move(then));
        return;
    }
    Save(song, std::nullopt, std::nullopt, std::move(then));
}

void SongSaver::SaveAs(const OpenSongRef& song, std::function<void()> then)
{
    m_choosePath(*song, [this, song, then = std::move(then)](std::wstring path) {
        m_errors.Guard(L"Saving a song", [&] {
            // The dialog has already asked whether the file may be replaced.
            const slipway::Result<slipway::FileStamp> existing = slipway::StampOf(path);
            Save(song, std::move(path),
                 existing.HasValue() ? std::optional{existing.Value()} : std::optional<slipway::FileStamp>{},
                 then);
        });
    });
}

winrt::fire_and_forget SongSaver::Save(OpenSongRef song, std::optional<std::wstring> path,
                                       std::optional<slipway::FileStamp> expected, std::function<void()> then)
{
    if (song->isSaving)
    {
        co_return;
    }
    try
    {
        song->isSaving = true;
        const SongRef content = song->editor.Current();
        const winrt::apartment_context uiThread;
        co_await winrt::resume_background();
        const auto outcome = SaveHere(content->Content(), song->path, path, expected);
        co_await uiThread;
        song->isSaving = false;
        const Outcome& result = outcome.get();
        if (result.HasValue())
        {
            const SavedMidi& saved = result.Value();
            song->copy = saved;
            song->editor.WasSaved(content);
            m_saved();
            m_notices.Show(saved.file.leftover ? CurrentTexts().oldFileRemains(*saved.file.leftover)
                                               : CurrentTexts().savedAs(slipway::NameIn(saved.path)));
            then();
            co_return;
        }
        if (path && song->copy && result.Error().kind == slipway::FileErrorKind::AlreadyExists)
        {
            // Another program has changed the copy, so it stays as it is.
            song->copy.reset();
            Save(song, std::nullopt, std::nullopt, std::move(then));
            co_return;
        }
        m_notices.Show(
            std::format(L"{} {}", CurrentTexts().notSaved(song->name), result.Error().Message()),
            slipway::Notices::Action{CurrentTexts().saveAs(), [this, song, then] { SaveAs(song, then); }});
    }
    catch (...)
    {
        song->isSaving = false;
        m_errors.ReportCurrentException(L"Saving a song");
    }
}

} // namespace calloo

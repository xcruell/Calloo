#include "Practice/PracticeStore.h"

#include "Midi/MidiWriter.h"
#include "Slipway.Core/Platform/Sha256.h"
#include "Slipway.Core/Settings/SettingsFile.h"

namespace calloo
{

namespace
{

constexpr const wchar_t* Measures = L"measures";
constexpr const wchar_t* Number = L"number";
constexpr const wchar_t* Trouble = L"trouble";
// More than any song has.
constexpr double MostMeasures = 1'000'000;

} // namespace

std::wstring PracticeNameOf(const SongContent& content)
{
    const std::vector<uint8_t> bytes = WriteMidi(content);
    slipway::Sha256 checksum;
    checksum.Add({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
    return checksum.Finish();
}

PracticeStore::PracticeStore(std::filesystem::path folder, const slipway::ProgramIdentity& program)
    : m_folder{std::move(folder)}, m_program{program}
{
}

slipway::Result<PracticeHistory> PracticeStore::Load(const std::wstring& name) const
{
    const auto loaded = slipway::SettingsFile{m_folder / (name + L".json"), m_program}.Load();
    if (!loaded.HasValue())
    {
        return loaded.Error();
    }
    PracticeHistory history;
    if (const slipway::JsonObject& entries = loaded.Value())
    {
        for (const slipway::JsonObject& entry : slipway::ReadObjects(entries.get(), Measures))
        {
            const std::optional<double> number = slipway::ReadNumber(entry.get(), Number);
            const std::optional<double> trouble = slipway::ReadNumber(entry.get(), Trouble);
            // Somebody may have changed the file.
            if (number && trouble && *number >= 0 && *number < MostMeasures)
            {
                history.SetTrouble(static_cast<int64_t>(*number), *trouble);
            }
        }
    }
    return history;
}

std::optional<slipway::FileError> PracticeStore::Save(const std::wstring& name,
                                                      const PracticeHistory& history) const
{
    const slipway::JsonObject entries = slipway::CreateJsonObject();
    slipway::WriteObjects(entries.get(), Measures, history.Troubles(), [](auto* object, const auto& entry) {
        slipway::WriteNumber(object, Number, static_cast<double>(entry.first));
        slipway::WriteNumber(object, Trouble, entry.second);
    });
    return slipway::SettingsFile{m_folder / (name + L".json"), m_program}.Save(entries, nullptr, {});
}

const std::filesystem::path& PracticeStore::Folder() const noexcept
{
    return m_folder;
}

} // namespace calloo

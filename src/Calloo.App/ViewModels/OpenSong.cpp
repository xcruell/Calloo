#include "pch.h"
#include "ViewModels/OpenSong.h"

#include "Slipway.Core/Domain/FolderPath.h"

namespace calloo
{

OpenSong::OpenSong(std::wstring filePath, SongRef song, Origin from)
    : path{std::move(filePath)}, name{slipway::NameIn(path)}, origin{from},
      editor{song, from != Origin::Unsaved}, score{std::make_shared<const Score>(song)}, keys{KeysOf(*song)},
      density{DensityOf(*song, DensityParts)}
{
}

void OpenSong::Show(const SongRef& song)
{
    const PartList& before = score->Piece().Parts();
    const PartSwitches old = std::exchange(switches, {});
    for (size_t index = 0; index < before.All().size(); ++index)
    {
        const Part& part = before.All()[index];
        const uint16_t place = song->Parts().IndexOf(part.track, part.channel);
        if (place != PartList::NoPart)
        {
            switches.silent[place] = old.silent[index];
            switches.hidden[place] = old.hidden[index];
            switches.alone[place] = old.alone[index];
        }
    }
    score = std::make_shared<const Score>(song);
    keys = KeysOf(*song);
    density = DensityOf(*song, DensityParts);
}

int64_t OpenSong::MeasureAt(int64_t anyTime) const
{
    const Song& piece = score->Piece();
    const int64_t tick = std::min(piece.Tempo().TickAt(anyTime), piece.EndTick() - 1);
    return piece.Meter().MeasureAt(std::max<int64_t>(tick, 0));
}

} // namespace calloo

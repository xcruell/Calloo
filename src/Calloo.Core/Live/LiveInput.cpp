#include "Live/LiveInput.h"

#include <algorithm>

namespace calloo
{

wil::shared_event LiveInput::CreateSignal()
{
    return wil::shared_event{wil::unique_event{wil::EventOptions::None}};
}

void LiveInput::Send(LiveSource source, const LiveMessage& message) noexcept
{
    const auto index = static_cast<size_t>(source);
    // Without a device for sound, nobody hears it, but it can still be seen and recorded.
    static_cast<void>(m_toPlay[index].Push(message));
    m_wakesSound.SetEvent();
    if (!m_toShow[index].Push(message))
    {
        m_hasLostSome = true;
    }
    m_hasPlayed.SetEvent();
}

std::optional<MidiMessage> LiveInput::NextToPlay() noexcept
{
    for (auto& queue : m_toPlay)
    {
        if (const std::optional<LiveMessage> message = queue.Pop())
        {
            return message->message;
        }
    }
    return std::nullopt;
}

const wil::shared_event& LiveInput::WakesSound() const noexcept
{
    return m_wakesSound;
}

std::vector<LiveMessage> LiveInput::TakePlayed()
{
    std::vector<LiveMessage> played;
    for (auto& queue : m_toShow)
    {
        while (const std::optional<LiveMessage> message = queue.Pop())
        {
            played.push_back(*message);
        }
    }
    std::ranges::stable_sort(played, {}, &LiveMessage::counter);
    return played;
}

bool LiveInput::HasLostSome() noexcept
{
    return m_hasLostSome.exchange(false);
}

HANDLE LiveInput::HasPlayed() const noexcept
{
    return m_hasPlayed.get();
}

} // namespace calloo

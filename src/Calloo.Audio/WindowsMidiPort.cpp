#include "MidiInput.h"

#include <Windows.h>
#include <mmeapi.h>
#include <wil/resource.h>
#include <wil/result.h>

namespace calloo
{

namespace
{

void ThrowIfFailed(MMRESULT result)
{
    if (result != MMSYSERR_NOERROR)
    {
        wchar_t text[MAXERRORLENGTH]{};
        midiInGetErrorTextW(result, text, MAXERRORLENGTH);
        THROW_HR_MSG(E_FAIL, "WinMM %u: %ls", result, text);
    }
}

// These say that the keyboard was pulled out meanwhile.
bool IsGone(MMRESULT result) noexcept
{
    return result == MMSYSERR_BADDEVICEID || result == MMSYSERR_NODRIVER || result == MMSYSERR_INVALHANDLE;
}

class WindowsMidiPort : public MidiPort
{
public:
    ~WindowsMidiPort() override
    {
        Close();
    }

    std::vector<std::wstring> Names() const override
    {
        std::vector<std::wstring> names;
        const UINT count = midiInGetNumDevs();
        for (UINT index = 0; index < count; ++index)
        {
            names.push_back(NameOf(index));
        }
        std::erase(names, std::wstring{});
        return names;
    }

    MidiPortState Open(const std::wstring& name, MidiReceiver& receiver) override
    {
        const UINT count = midiInGetNumDevs();
        UINT index = 0;
        while (index < count && NameOf(index) != name)
        {
            ++index;
        }
        if (index == count)
        {
            return MidiPortState::Closed;
        }
        const MMRESULT opened =
            midiInOpen(&m_input, index, reinterpret_cast<DWORD_PTR>(&WindowsMidiPort::Arrived),
                       reinterpret_cast<DWORD_PTR>(&receiver), CALLBACK_FUNCTION);
        if (opened == MMSYSERR_ALLOCATED || opened == MMSYSERR_NOMEM)
        {
            // Drivers for USB say the second one if another program was first.
            m_input = nullptr;
            return MidiPortState::InUse;
        }
        if (IsGone(opened))
        {
            m_input = nullptr;
            return MidiPortState::Closed;
        }
        ThrowIfFailed(opened);
        if (const MMRESULT started = midiInStart(m_input); started != MMSYSERR_NOERROR)
        {
            Close();
            if (IsGone(started))
            {
                return MidiPortState::Closed;
            }
            ThrowIfFailed(started);
        }
        return MidiPortState::Open;
    }

    void Close() noexcept override
    {
        if (m_input)
        {
            // A keyboard that is gone answers with errors, but its handle still has to be closed.
            for (const MMRESULT result : {midiInStop(m_input), midiInClose(m_input)})
            {
                LOG_HR_IF(E_FAIL, result != MMSYSERR_NOERROR && !IsGone(result));
            }
            m_input = nullptr;
        }
    }

private:
    // Empty if it disappeared meanwhile.
    static std::wstring NameOf(UINT index)
    {
        MIDIINCAPSW properties{};
        const MMRESULT result = midiInGetDevCapsW(index, &properties, sizeof(properties));
        if (IsGone(result))
        {
            return {};
        }
        ThrowIfFailed(result);
        return properties.szPname;
    }

    static void CALLBACK Arrived(HMIDIIN, UINT kind, DWORD_PTR receiver, DWORD_PTR packed, DWORD_PTR) noexcept
    {
        if (kind == MIM_DATA)
        {
            reinterpret_cast<MidiReceiver*>(receiver)->Receive(static_cast<uint32_t>(packed));
        }
    }

    HMIDIIN m_input{};
};

} // namespace

std::unique_ptr<MidiPort> CreateWindowsMidiPort()
{
    return std::make_unique<WindowsMidiPort>();
}

} // namespace calloo

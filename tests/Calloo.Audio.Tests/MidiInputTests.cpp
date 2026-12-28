#include <CppUnitTest.h>

#include <initializer_list>
#include <vector>

#include "MidiInput.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace calloo::tests
{

namespace
{

// Keyboards that only exist in a test.
class PretendedPort : public MidiPort
{
public:
    struct Desk
    {
        std::vector<std::wstring> names;
        std::wstring open;
        MidiPortState answer{MidiPortState::Open};
        int openings{};
        MidiReceiver* receiver{};

        void Send(std::initializer_list<uint32_t> packed) const
        {
            for (const uint32_t message : packed)
            {
                receiver->Receive(message);
            }
        }
    };

    explicit PretendedPort(Desk& desk) : m_desk{desk} {}

    std::vector<std::wstring> Names() const override
    {
        return m_desk.names;
    }
    MidiPortState Open(const std::wstring& name, MidiReceiver& receiver) override
    {
        ++m_desk.openings;
        if (m_desk.answer == MidiPortState::Open)
        {
            m_desk.open = name;
            m_desk.receiver = &receiver;
        }
        return m_desk.answer;
    }
    void Close() noexcept override
    {
        m_desk.open.clear();
        m_desk.receiver = nullptr;
    }

private:
    Desk& m_desk;
};

struct Input
{
    PretendedPort::Desk desk;
    std::vector<MidiMessage> sent;
    MidiInput input{std::make_unique<PretendedPort>(desk),
                    [this](const LiveMessage& message) { sent.push_back(message.message); }};
};

} // namespace

TEST_CLASS(MidiInputTests)
{
public:
    TEST_METHOD(TidiesUpWhatArrives)
    {
        Input all;
        all.desk.names = {L"Keyboard"};
        all.input.Update();
        // A note on another channel, its release as a silent note, the clock, pressure, a program and a bank.
        all.desk.Send({0x503C93, 0x003C93, 0xF8, 0xFE, 0x40D3, 0x05C3, 0x0100B3, 0x7F40B3, 0x4000E3});
        const std::vector<MidiMessage> expected{{MidiStatus::NoteOn, 60, 80},
                                                {MidiStatus::NoteOff, 60, 0},
                                                {MidiStatus::Controller, 64, 127},
                                                {MidiStatus::PitchBend, 0, 64}};
        Assert::IsTrue(expected == all.sent);
    }

    TEST_METHOD(ReleasesKeysWhenThePlugIsPulled)
    {
        Input all;
        all.desk.names = {L"Keyboard"};
        all.input.Update();
        all.desk.Send({0x503C90, 0x504090, 0x7F40B0});
        all.sent.clear();
        all.desk.names.clear();
        all.input.Update();
        const std::vector<MidiMessage> expected{
            {MidiStatus::NoteOff, 60, 0}, {MidiStatus::NoteOff, 64, 0}, {MidiStatus::Controller, 64, 0}};
        Assert::IsTrue(expected == all.sent);
        Assert::IsTrue(all.input.State() == MidiInputState{});
        // Back again, it works at once.
        all.desk.names = {L"Keyboard"};
        all.input.Update();
        Assert::IsTrue(all.input.State().port == MidiPortState::Open);
    }

    TEST_METHOD(UsesTheChosenKeyboard)
    {
        Input all;
        all.desk.names = {L"First", L"Second"};
        all.input.Choose(L"Second");
        Assert::AreEqual<std::wstring>(L"Second", all.desk.open);
        // Something else was plugged in. The connection stays.
        all.desk.names.push_back(L"Third");
        all.input.Update();
        Assert::AreEqual(1, all.desk.openings);
        all.desk.names = {L"First"};
        all.input.Update();
        Assert::AreEqual<std::wstring>(L"First", all.input.State().used);
        all.desk.names = {L"First", L"Second"};
        all.input.Update();
        Assert::AreEqual<std::wstring>(L"Second", all.desk.open);
    }

    TEST_METHOD(SaysWhenAnotherProgramUsesIt)
    {
        Input all;
        all.desk.names = {L"Keyboard"};
        all.desk.answer = MidiPortState::InUse;
        all.input.Update();
        Assert::IsTrue(all.input.State().port == MidiPortState::InUse);
        Assert::AreEqual<std::wstring>(L"Keyboard", all.input.State().used);
        all.desk.answer = MidiPortState::Open;
        all.input.Update();
        Assert::IsTrue(all.input.State().port == MidiPortState::Open);
    }
};

} // namespace calloo::tests

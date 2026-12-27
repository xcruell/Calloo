#pragma once

#include <functional>

#include <Windows.h>
#include <cfgmgr32.h>
#include <wil/resource.h>

namespace calloo
{

// Tells when something was plugged in or out, as long as it lives.
class DeviceChanges
{
public:
    // changed runs on a thread of Windows, once for all changes that come together: a single keyboard consists
    // of several devices. It must not throw.
    explicit DeviceChanges(std::function<void()> changed);
    ~DeviceChanges();
    DeviceChanges(const DeviceChanges&) = delete;
    DeviceChanges& operator=(const DeviceChanges&) = delete;

private:
    static DWORD CALLBACK Notice(HCMNOTIFICATION, PVOID context, CM_NOTIFY_ACTION action,
                                 PCM_NOTIFY_EVENT_DATA, DWORD) noexcept;
    static void CALLBACK Tell(PTP_CALLBACK_INSTANCE, PVOID context, PTP_TIMER) noexcept;

    std::function<void()> m_changed;
    wil::unique_threadpool_timer m_timer;
    HCMNOTIFICATION m_notification{};
};

} // namespace calloo

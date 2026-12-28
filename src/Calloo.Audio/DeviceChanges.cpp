#include "DeviceChanges.h"

#include <wil/result.h>
#include <wil/win32_helpers.h>

namespace calloo
{

DeviceChanges::DeviceChanges(std::function<void()> changed)
    : m_changed{std::move(changed)}, m_timer{CreateThreadpoolTimer(&DeviceChanges::Tell, this, nullptr)}
{
    THROW_LAST_ERROR_IF_NULL(m_timer);
    CM_NOTIFY_FILTER filter{.cbSize = sizeof(filter),
                            .Flags = CM_NOTIFY_FILTER_FLAG_ALL_INTERFACE_CLASSES,
                            .FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE};
    const CONFIGRET result = CM_Register_Notification(&filter, this, &DeviceChanges::Notice, &m_notification);
    THROW_IF_WIN32_ERROR(CM_MapCrToWin32Err(result, ERROR_GEN_FAILURE));
}

DeviceChanges::~DeviceChanges()
{
    // Waits for a call that is still running.
    CM_Unregister_Notification(m_notification);
}

DWORD CALLBACK DeviceChanges::Notice(HCMNOTIFICATION, PVOID context, CM_NOTIFY_ACTION action,
                                     PCM_NOTIFY_EVENT_DATA, DWORD) noexcept
{
    if (action == CM_NOTIFY_ACTION_DEVICEINTERFACEARRIVAL ||
        action == CM_NOTIFY_ACTION_DEVICEINTERFACEREMOVAL)
    {
        // Starts anew with each further device.
        FILETIME due =
            wil::filetime::from_int64(static_cast<ULONGLONG>(-300 * wil::filetime_duration::one_millisecond));
        SetThreadpoolTimer(static_cast<DeviceChanges*>(context)->m_timer.get(), &due, 0, 0);
    }
    return ERROR_SUCCESS;
}

void CALLBACK DeviceChanges::Tell(PTP_CALLBACK_INSTANCE, PVOID context, PTP_TIMER) noexcept
{
    static_cast<DeviceChanges*>(context)->m_changed();
}

} // namespace calloo

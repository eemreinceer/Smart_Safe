#pragma once

#include <stdint.h>

// A new presentation requires sustained silence. An unreadable target or a
// reader error breaks the absence window, even if no UID was returned.
class RfidFieldSession
{
public:
    uint32_t observe(bool absenceConfirmed, uint32_t nowMs)
    {
        if (!absenceConfirmed)
        {
            trackingAbsence = false;
            rearmed = false;
        }
        else if (!trackingAbsence)
        {
            absenceSinceMs = nowMs;
            trackingAbsence = true;
        }
        else if (!rearmed && nowMs - absenceSinceMs >= kFieldClearMs)
        {
            if (++session == 0) ++session;
            rearmed = true;
        }

        return session;
    }

private:
    static constexpr uint32_t kFieldClearMs = 2000;
    uint32_t session = 1;
    uint32_t absenceSinceMs = 0;
    bool trackingAbsence = false;
    bool rearmed = false;
};

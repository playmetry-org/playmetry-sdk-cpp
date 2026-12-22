#pragma once

#include "Playmetry/Config/Timestamp.h"

namespace Playmetry
{
    namespace Helper
    {
        //////////////////////////////////////////////////////////////////////////
        // The date and time the device shows. The player may change it.
        Timestamp getSystemTimestamp();
        //////////////////////////////////////////////////////////////////////////
        // Milliseconds since some moment before the start of the process.
        // Nobody can change it, and it keeps running while the device sleeps:
        // a phone spends most of a day asleep, and a counter that stops there
        // would call yesterday's session today's.
        Timestamp getMonotonicTimestamp();
        //////////////////////////////////////////////////////////////////////////
    }
}

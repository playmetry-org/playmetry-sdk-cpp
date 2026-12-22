#pragma once

#include "EClockType.h"

#include "Playmetry/Config/Timestamp.h"

namespace Playmetry
{
    // When something happened, and by whose clock.
    struct MomentDesc
    {
        Timestamp timestamp = 0;
        EClockType clock = ECT_DEVICE;
    };
}

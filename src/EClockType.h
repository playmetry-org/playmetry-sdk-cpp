#pragma once

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    // Whose clock an event is stamped with.
    enum EClockType
    {
        // Nothing was heard from the server yet. The server corrects such a
        // batch itself: it compares the moment of sending with its own clock.
        ECT_DEVICE,

        // The server's clock, carried on by the device's monotonic counter.
        ECT_SERVER
    };
    //////////////////////////////////////////////////////////////////////////
}

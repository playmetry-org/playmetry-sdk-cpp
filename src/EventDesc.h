#pragma once

#include "MomentDesc.h"

#include "Playmetry/Config/Deque.h"
#include "Playmetry/Config/String.h"
#include "Playmetry/Config/Vector.h"

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    // One event of the queue.
    struct EventDesc
    {
        MomentDesc moment;

        // It has been in the air at least once. The server recognises a
        // repeat by the same id and the same stamp, so from then on neither
        // the stamp nor the clock may change.
        bool sent = false;

        // The serialised event without its stamp.
        String json;

        // Version, build and plan at enqueue time. No credentials.
        String release;
    };
    //////////////////////////////////////////////////////////////////////////
    typedef Deque<EventDesc> DequeEvents;
    typedef Vector<EventDesc> VectorEvents;
    //////////////////////////////////////////////////////////////////////////
}

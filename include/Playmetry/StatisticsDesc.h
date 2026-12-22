#pragma once

#include "Playmetry/Config/Config.h"

namespace Playmetry
{
    struct StatisticsDesc
    {
        // Events that wait, including those of the request in the air.
        size_t queued = 0;

        // Purchases that wait for the price of their product.
        size_t heldPurchases = 0;

        uint64_t tracked = 0;
        uint64_t delivered = 0;

        // Not taken by the server: the tracking plan has no such event, or
        // the event came without what the plan requires.
        uint64_t refused = 0;

        // Taken without the parameters the tracking plan does not have.
        uint64_t trimmed = 0;

        // Dropped because the queue was full.
        uint64_t overflowed = 0;

        uint64_t retries = 0;

        // Install tokens received.
        uint64_t registered = 0;

        int32_t lastStatus = 0;
    };
}

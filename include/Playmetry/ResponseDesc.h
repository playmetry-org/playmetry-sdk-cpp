#pragma once

#include "Playmetry/Config/String.h"

namespace Playmetry
{
    // What the host learned about a request.
    struct ResponseDesc
    {
        // The HTTP status, or 0 when no answer came at all.
        int32_t status = 0;

        // The Retry-After header in milliseconds, or 0 when there was none.
        uint64_t retryAfterMilliseconds = 0;

        // The body, whatever the status. The server's time, the install token
        // and the difference between "never" and "not now" are all in it:
        // without a body a client still delivers, but cannot register, keeps
        // the device's date and repeats a batch the server will never take.
        String body;
    };
}

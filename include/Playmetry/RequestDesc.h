#pragma once

#include "Playmetry/HeaderDesc.h"

#include "Playmetry/Config/String.h"

namespace Playmetry
{
    // One HTTP POST the host has to make.
    struct RequestDesc
    {
        String url;
        VectorHeaders headers;
        String body;
    };
}

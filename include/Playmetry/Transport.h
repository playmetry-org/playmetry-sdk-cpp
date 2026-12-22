#pragma once

#include "Playmetry/RequestDesc.h"
#include "Playmetry/ResponseDesc.h"

#include "Playmetry/Config/Lambda.h"
#include "Playmetry/Config/Timestamp.h"

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    typedef Lambda<void( const ResponseDesc & )> LambdaResponse;
    //////////////////////////////////////////////////////////////////////////
    // The host performs one POST and calls the response lambda exactly once:
    // from any thread, at any time, including before it returns, and even
    // when the request could not be started.
    typedef Lambda<void( const RequestDesc &, const LambdaResponse & )> LambdaSend;
    //////////////////////////////////////////////////////////////////////////
    // A clock in milliseconds.
    typedef Lambda<Timestamp()> LambdaClock;
    //////////////////////////////////////////////////////////////////////////
}

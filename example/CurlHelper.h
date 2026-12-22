#pragma once

#include "Playmetry/Transport.h"

namespace PlaymetryExample
{
    namespace Helper
    {
        //////////////////////////////////////////////////////////////////////////
        // One POST through libcurl. It blocks until the answer comes; an
        // engine would hand the request to its HTTP thread and answer from
        // there.
        void sendCurlRequest( const Playmetry::RequestDesc & _request, const Playmetry::LambdaResponse & _response );
        //////////////////////////////////////////////////////////////////////////
    }
}

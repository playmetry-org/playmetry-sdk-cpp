#pragma once

#include "Playmetry/Transport.h"

#include "Playmetry/Config/Lambda.h"
#include "Playmetry/Config/Timestamp.h"
#include "Playmetry/Config/Vector.h"

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    typedef Vector<RequestDesc> VectorRequests;
    typedef Vector<LambdaResponse> VectorResponses;
    typedef Lambda<void( const RequestDesc &, ResponseDesc * const )> LambdaScript;
    //////////////////////////////////////////////////////////////////////////
    // A host that answers what the test tells it to, with clocks the test moves.
    class TestHost
    {
    public:
        TestHost();
        ~TestHost();

    public:
        // The answer to every request, unless a script is set.
        void setAnswer( int32_t _status );
        void setAnswer( int32_t _status, uint64_t _retryAfterMilliseconds );
        void setAnswer( int32_t _status, const String & _body );

        // Every answer from now on tells this time, and it moves on together
        // with the other clocks.
        void setServerTimestamp( Timestamp _timestamp );

        // The answer chosen by the request.
        void setScript( const LambdaScript & _script );

        // True: requests stay in the air until release().
        void setHold( bool _hold );

    public:
        // The date the device shows.
        Timestamp getTimestamp() const;
        Timestamp getMonotonicTimestamp() const;
        Timestamp getServerTimestamp() const;

    public:
        void advanceTime( uint64_t _milliseconds );

        // The player opens the settings and changes the date.
        void changeDate( int64_t _milliseconds );

    public:
        size_t getRequestCount() const;
        const RequestDesc & getRequest( size_t _index ) const;
        void clearRequests();

    public:
        LambdaSend makeSend();
        LambdaClock makeSystemClock();
        LambdaClock makeMonotonicClock();

    public:
        void release( int32_t _status );
        void release( int32_t _status, const String & _body );

        // These tell the server's time, if it is set, like any other answer.
        void releaseFirst( const ResponseDesc & _response );
        void releaseAll( const ResponseDesc & _response );

    protected:
        void send_( const RequestDesc & _request, const LambdaResponse & _response );
        void stampResponse_( ResponseDesc * const _response ) const;

    protected:
        Timestamp m_timestamp;
        Timestamp m_monotonicTimestamp;
        Timestamp m_serverTimestamp;

        VectorRequests m_requests;
        VectorResponses m_pending;

        ResponseDesc m_answer;
        LambdaScript m_script;

        bool m_hold;
    };
    //////////////////////////////////////////////////////////////////////////
}

#include "TestHost.h"

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    const Timestamp TEST_START_TIMESTAMP = 1800000000000ULL;
    const Timestamp TEST_START_MONOTONIC_TIMESTAMP = 5000000ULL;
    const int32_t TEST_DEFAULT_STATUS = 200;
    //////////////////////////////////////////////////////////////////////////
    TestHost::TestHost()
        : m_timestamp( TEST_START_TIMESTAMP )
        , m_monotonicTimestamp( TEST_START_MONOTONIC_TIMESTAMP )
        , m_serverTimestamp( 0 )
        , m_hold( false )
    {
        m_answer.status = TEST_DEFAULT_STATUS;
    }
    //////////////////////////////////////////////////////////////////////////
    TestHost::~TestHost()
    {
    }
    //////////////////////////////////////////////////////////////////////////
    void TestHost::setAnswer( int32_t _status )
    {
        this->setAnswer( _status, 0 );
    }
    //////////////////////////////////////////////////////////////////////////
    void TestHost::setAnswer( int32_t _status, uint64_t _retryAfterMilliseconds )
    {
        m_answer.status = _status;
        m_answer.retryAfterMilliseconds = _retryAfterMilliseconds;
        m_answer.body.clear();
    }
    //////////////////////////////////////////////////////////////////////////
    void TestHost::setAnswer( int32_t _status, const String & _body )
    {
        this->setAnswer( _status, 0 );

        m_answer.body = _body;
    }
    //////////////////////////////////////////////////////////////////////////
    void TestHost::setServerTimestamp( Timestamp _timestamp )
    {
        m_serverTimestamp = _timestamp;
    }
    //////////////////////////////////////////////////////////////////////////
    void TestHost::setScript( const LambdaScript & _script )
    {
        m_script = _script;
    }
    //////////////////////////////////////////////////////////////////////////
    void TestHost::setHold( bool _hold )
    {
        m_hold = _hold;
    }
    //////////////////////////////////////////////////////////////////////////
    Timestamp TestHost::getTimestamp() const
    {
        return m_timestamp;
    }
    //////////////////////////////////////////////////////////////////////////
    Timestamp TestHost::getMonotonicTimestamp() const
    {
        return m_monotonicTimestamp;
    }
    //////////////////////////////////////////////////////////////////////////
    Timestamp TestHost::getServerTimestamp() const
    {
        return m_serverTimestamp;
    }
    //////////////////////////////////////////////////////////////////////////
    void TestHost::advanceTime( uint64_t _milliseconds )
    {
        m_timestamp += _milliseconds;
        m_monotonicTimestamp += _milliseconds;

        if( m_serverTimestamp == 0 )
        {
            return;
        }

        m_serverTimestamp += _milliseconds;
    }
    //////////////////////////////////////////////////////////////////////////
    void TestHost::changeDate( int64_t _milliseconds )
    {
        m_timestamp = static_cast<Timestamp>(static_cast<int64_t>(m_timestamp) + _milliseconds);
    }
    //////////////////////////////////////////////////////////////////////////
    size_t TestHost::getRequestCount() const
    {
        size_t requestCount = m_requests.size();

        return requestCount;
    }
    //////////////////////////////////////////////////////////////////////////
    const RequestDesc & TestHost::getRequest( size_t _index ) const
    {
        const RequestDesc & request = m_requests.at( _index );

        return request;
    }
    //////////////////////////////////////////////////////////////////////////
    void TestHost::clearRequests()
    {
        m_requests.clear();
    }
    //////////////////////////////////////////////////////////////////////////
    LambdaSend TestHost::makeSend()
    {
        LambdaSend send = [this]( const RequestDesc & _request, const LambdaResponse & _response )
        {
            this->send_( _request, _response );
        };

        return send;
    }
    //////////////////////////////////////////////////////////////////////////
    LambdaClock TestHost::makeSystemClock()
    {
        LambdaClock clock = [this]()
        {
            return m_timestamp;
        };

        return clock;
    }
    //////////////////////////////////////////////////////////////////////////
    LambdaClock TestHost::makeMonotonicClock()
    {
        LambdaClock clock = [this]()
        {
            return m_monotonicTimestamp;
        };

        return clock;
    }
    //////////////////////////////////////////////////////////////////////////
    void TestHost::release( int32_t _status )
    {
        this->release( _status, String() );
    }
    //////////////////////////////////////////////////////////////////////////
    void TestHost::release( int32_t _status, const String & _body )
    {
        ResponseDesc response;
        response.status = _status;
        response.body = _body;

        VectorResponses pending;
        pending.swap( m_pending );

        for( const LambdaResponse & lambda : pending )
        {
            lambda( response );
        }
    }
    //////////////////////////////////////////////////////////////////////////
    void TestHost::releaseFirst( const ResponseDesc & _response )
    {
        if( m_pending.empty() == true )
        {
            return;
        }

        LambdaResponse lambda = m_pending.front();

        m_pending.erase( m_pending.begin() );

        ResponseDesc response = _response;

        this->stampResponse_( &response );

        lambda( response );
    }
    //////////////////////////////////////////////////////////////////////////
    void TestHost::releaseAll( const ResponseDesc & _response )
    {
        size_t pendingCount = m_pending.size();

        for( size_t index = 0; index != pendingCount; ++index )
        {
            this->releaseFirst( _response );
        }
    }
    //////////////////////////////////////////////////////////////////////////
    void TestHost::send_( const RequestDesc & _request, const LambdaResponse & _response )
    {
        m_requests.push_back( _request );

        if( m_hold == true )
        {
            m_pending.push_back( _response );

            return;
        }

        ResponseDesc response = m_answer;

        if( m_script != nullptr )
        {
            response = ResponseDesc();

            m_script( _request, &response );
        }

        this->stampResponse_( &response );

        _response( response );
    }
    //////////////////////////////////////////////////////////////////////////
    void TestHost::stampResponse_( ResponseDesc * const _response ) const
    {
        if( m_serverTimestamp == 0 )
        {
            return;
        }

        String stamp = "\"server_ms\":" + std::to_string( m_serverTimestamp ) + "}";

        if( _response->body.empty() == true )
        {
            const String & body = m_requests.back().body;
            size_t count = 0;
            size_t at = 0;
            while( (at = body.find( "{\"ts\":", at )) != String::npos )
            {
                ++at;
                ++count;
            }
            _response->body = "{\"accepted\":" + std::to_string( count ) + "," + stamp;

            return;
        }

        _response->body.pop_back();
        _response->body += "," + stamp;
    }
    //////////////////////////////////////////////////////////////////////////
}

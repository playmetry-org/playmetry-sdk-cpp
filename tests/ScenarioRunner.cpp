#include "ScenarioRunner.h"

#include <cstdio>
#include <cstdlib>

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    const Char * const SCENARIO_INGEST_URL = "http://host/v1/ingest";
    const Char * const SCENARIO_REGISTER_URL = "http://host/v1/register";
    const Char * const SCENARIO_BUILD_TOKEN = "build-token";
    const Char * const SCENARIO_INSTALL_ID = "install-1";
    const Char * const SCENARIO_EVENT_NAME_FIELD = "\"name\":\"";
    const Char * const SCENARIO_EVENT_TIMESTAMP_FIELD = "\"ts\":";
    const Char * const SCENARIO_EVENTS_FIELD = "\"events\":";
    const Timestamp SCENARIO_START_TIMESTAMP = 1800000000000ULL;
    const Timestamp SCENARIO_START_MONOTONIC_TIMESTAMP = 5000000ULL;
    //////////////////////////////////////////////////////////////////////////
    namespace Detail
    {
        //////////////////////////////////////////////////////////////////////////
        // Takes the first word off the text.
        static String popWord( String * const _text )
        {
            size_t size = _text->find( ' ' );

            String word = _text->substr( 0, size );

            if( size == String::npos )
            {
                _text->clear();

                return word;
            }

            _text->erase( 0, size + 1 );

            return word;
        }
        //////////////////////////////////////////////////////////////////////////
        static VectorStrings splitWords( const String & _text )
        {
            VectorStrings words;

            String text = _text;

            while( text.empty() == false )
            {
                String word = Detail::popWord( &text );

                words.push_back( word );
            }

            return words;
        }
        //////////////////////////////////////////////////////////////////////////
        static String getText( const String & _word )
        {
            if( _word == "-" )
            {
                return String();
            }

            return _word;
        }
        //////////////////////////////////////////////////////////////////////////
        static uint64_t getNumber( const String & _word )
        {
            uint64_t number = std::strtoull( _word.c_str(), nullptr, 10 );

            return number;
        }
        //////////////////////////////////////////////////////////////////////////
        static int64_t getSignedNumber( const String & _word )
        {
            int64_t number = std::strtoll( _word.c_str(), nullptr, 10 );

            return number;
        }
        //////////////////////////////////////////////////////////////////////////
        static double getReal( const String & _word )
        {
            double number = std::strtod( _word.c_str(), nullptr );

            return number;
        }
        //////////////////////////////////////////////////////////////////////////
        // "200 {"accepted":1}"
        static ResponseDesc getResponse( const String & _text )
        {
            String text = _text;
            String status = Detail::popWord( &text );

            ResponseDesc response;
            response.status = static_cast<int32_t>(Detail::getSignedNumber( status ));
            response.body = text;

            return response;
        }
        //////////////////////////////////////////////////////////////////////////
        // "level=i:3"
        static bool getParameter( const String & _word, ParameterDesc * const _parameter )
        {
            size_t equality = _word.find( '=' );

            if( equality == String::npos || _word.size() < equality + 3 )
            {
                return false;
            }

            Char type = _word[equality + 1];
            String text = _word.substr( equality + 3 );

            _parameter->name = _word.substr( 0, equality );

            switch( type )
            {
            case 'i':
                {
                    _parameter->value = Detail::getSignedNumber( text );
                }break;
            case 'r':
                {
                    _parameter->value = Detail::getReal( text );
                }break;
            case 'b':
                {
                    _parameter->value = text == "true";
                }break;
            case 's':
                {
                    _parameter->value = text;
                }break;
            default:
                {
                    return false;
                }break;
            }

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        static VectorStrings getEventNames( const String & _body )
        {
            VectorStrings names;

            String field = SCENARIO_EVENT_NAME_FIELD;

            for( size_t position = _body.find( field ); position != String::npos; position = _body.find( field, position ) )
            {
                position += field.size();

                size_t end = _body.find( '"', position );

                String name = _body.substr( position, end - position );

                names.push_back( name );
            }

            return names;
        }
        //////////////////////////////////////////////////////////////////////////
        static bool getEventTimestamp( const String & _body, uint64_t _number, Timestamp * const _timestamp )
        {
            String field = SCENARIO_EVENT_TIMESTAMP_FIELD;

            size_t position = 0;

            for( uint64_t index = 0; index != _number; ++index )
            {
                position = _body.find( field, position );

                if( position == String::npos )
                {
                    return false;
                }

                position += field.size();
            }

            *_timestamp = std::strtoull( _body.c_str() + position, nullptr, 10 );

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        static bool getHeader( const RequestDesc & _request, const String & _name, String * const _value )
        {
            for( const HeaderDesc & header : _request.headers )
            {
                if( header.name != _name )
                {
                    continue;
                }

                *_value = header.value;

                return true;
            }

            return false;
        }
        //////////////////////////////////////////////////////////////////////////
    }
    //////////////////////////////////////////////////////////////////////////
    ScenarioRunner::ScenarioRunner( const String & _name )
        : m_name( _name )
    {
        m_desc.url = SCENARIO_INGEST_URL;
        m_desc.project = "game";
        m_desc.installId = SCENARIO_INSTALL_ID;
        m_desc.sessionId = "session-1";
        m_desc.appVersion = "1.2.3";
        m_desc.plan = "0123456789abcdef";
        m_desc.retryJitter = false;

        m_ingestAnswer.status = 200;
        m_registerAnswer.status = 200;

        m_host.setScript( [this]( const RequestDesc & _request, ResponseDesc * const _response )
        {
            this->answerRequest_( _request, _response );
        } );
    }
    //////////////////////////////////////////////////////////////////////////
    ScenarioRunner::~ScenarioRunner()
    {
    }
    //////////////////////////////////////////////////////////////////////////
    uint32_t ScenarioRunner::run( const String & _text )
    {
        uint32_t failureCount = 0;
        uint32_t lineNumber = 0;

        String text = _text;

        while( text.empty() == false )
        {
            size_t size = text.find( '\n' );

            String line = text.substr( 0, size );

            text.erase( 0, size == String::npos ? size : size + 1 );

            ++lineNumber;

            if( line.empty() == true || line.front() == '#' )
            {
                continue;
            }

            if( this->perform_( line ) == true )
            {
                continue;
            }

            ++failureCount;

            std::fprintf( stderr, "%s:%u: %s\n"
                , m_name.c_str()
                , lineNumber
                , line.c_str()
            );
        }

        return failureCount;
    }
    //////////////////////////////////////////////////////////////////////////
    bool ScenarioRunner::perform_( const String & _line )
    {
        String rest = _line;
        String command = Detail::popWord( &rest );

        VectorStrings words = Detail::splitWords( rest );

        if( command == "register" )
        {
            m_desc.registerUrl = SCENARIO_REGISTER_URL;
            m_desc.token = SCENARIO_BUILD_TOKEN;

            return true;
        }

        if( command == "option" )
        {
            bool known = this->setOption_( words.at( 0 ), Detail::getNumber( words.at( 1 ) ) );

            return known;
        }

        if( command == "advance" )
        {
            m_host.advanceTime( Detail::getNumber( rest ) );

            return true;
        }

        if( command == "date" )
        {
            m_host.changeDate( Detail::getSignedNumber( rest ) );

            return true;
        }

        if( command == "server_time" )
        {
            int64_t timestamp = static_cast<int64_t>(m_host.getTimestamp()) + Detail::getSignedNumber( rest );

            m_host.setServerTimestamp( static_cast<Timestamp>(timestamp) );

            return true;
        }

        if( command == "answer" )
        {
            m_ingestAnswer = Detail::getResponse( rest );
            m_registerAnswer = m_ingestAnswer;

            return true;
        }

        if( command == "script" )
        {
            String address = Detail::popWord( &rest );

            ResponseDesc & answer = address == "register" ? m_registerAnswer : m_ingestAnswer;

            answer = Detail::getResponse( rest );

            return true;
        }

        const ClientPtr & client = this->getClient_();

        if( command == "track" )
        {
            bool successful = this->trackEvent_( words, 0, 0 );

            return successful;
        }

        if( command == "track_ago" )
        {
            Timestamp timestamp = m_host.getTimestamp() - Detail::getNumber( words.at( 0 ) );

            bool successful = this->trackEvent_( words, 1, timestamp );

            return successful;
        }

        if( command == "product" )
        {
            ProductDesc product;
            product.id = words.at( 0 );
            product.price = Detail::getReal( words.at( 1 ) );
            product.currency = words.at( 2 );

            client->setProduct( product );

            return true;
        }

        if( command == "purchase" )
        {
            PurchaseDesc purchase;
            purchase.transactionId = Detail::getText( words.at( 0 ) );
            purchase.productId = Detail::getText( words.at( 1 ) );
            purchase.quantity = static_cast<uint32_t>(Detail::getNumber( words.at( 2 ) ));

            bool accepted = client->trackPurchase( purchase );

            return accepted == (words.at( 3 ) == "accepted");
        }

        if( command == "ad" )
        {
            AdRevenueDesc revenue;
            revenue.amount = Detail::getReal( words.at( 0 ) );
            revenue.currency = words.at( 1 );
            revenue.network = Detail::getText( words.at( 2 ) );
            revenue.format = Detail::getText( words.at( 3 ) );
            revenue.placement = Detail::getText( words.at( 4 ) );

            client->trackAdRevenue( revenue );

            return true;
        }

        if( command == "active" )
        {
            client->setActive( rest == "true" );
            return true;
        }

        if( command == "consent" )
        {
            client->setConsent( rest == "true" );

            return true;
        }

        if( command == "splits" )
        {
            client->setConfigSplitIds( Detail::getText( rest ) );

            return true;
        }

        if( command == "user" )
        {
            String userId = Detail::getText( rest );

            client->setUserId( userId );

            return true;
        }

        if( command == "tick" )
        {
            client->tick();

            return true;
        }

        if( command == "flush" )
        {
            client->flush();

            return true;
        }

        if( command == "hold" )
        {
            m_host.setHold( rest != "off" );

            return true;
        }

        if( command == "release" )
        {
            m_host.releaseAll( Detail::getResponse( rest ) );

            return true;
        }

        if( command == "release_first" )
        {
            m_host.releaseFirst( Detail::getResponse( rest ) );

            return true;
        }

        if( command == "restart" )
        {
            String state;
            this->restart_( Detail::getNumber( rest ), &state );

            m_client->restore( state );

            return true;
        }

        if( command == "restart_damaged" )
        {
            String state;
            this->restart_( 0, &state );

            state.erase( 0, state.size() / 2 );

            m_client->restore( state );

            return true;
        }

        if( command == "restart_refused" )
        {
            String state;
            this->restart_( Detail::getNumber( rest ), &state );

            m_client->setConsent( false );
            m_client->restore( state );

            return true;
        }

        if( command == "restart_late" )
        {
            String state;
            this->restart_( Detail::getNumber( words.at( 0 ) ), &state );

            bool successful = this->trackEvent_( words, 1, 0 );

            m_client->restore( state );

            return successful;
        }

        if( command == "remember_install" )
        {
            client->getInstallId( &m_rememberedInstallId );

            return true;
        }

        if( command == "expect" )
        {
            String what = Detail::popWord( &rest );

            bool met = this->performExpectation_( what, rest );

            return met;
        }

        return false;
    }
    //////////////////////////////////////////////////////////////////////////
    bool ScenarioRunner::performExpectation_( const String & _what, const String & _rest )
    {
        size_t requestCount = m_host.getRequestCount();

        if( _what == "requests" )
        {
            return requestCount == Detail::getNumber( _rest );
        }

        VectorStrings words = Detail::splitWords( _rest );

        if( _what == "stat" )
        {
            bool met = this->checkStatistics_( words.at( 0 ), Detail::getNumber( words.at( 1 ) ) );

            return met;
        }

        if( _what == "install" )
        {
            bool met = this->checkInstall_( _rest );

            return met;
        }

        if( requestCount == 0 )
        {
            return false;
        }

        const RequestDesc & request = m_host.getRequest( requestCount - 1 );

        if( _what == "request" )
        {
            const Char * url = _rest == "register" ? SCENARIO_REGISTER_URL : SCENARIO_INGEST_URL;

            return request.url == url;
        }

        if( _what == "body" )
        {
            return request.body.find( _rest ) != String::npos;
        }

        if( _what == "header" )
        {
            size_t colon = _rest.find( ": " );

            String value;
            if( Detail::getHeader( request, _rest.substr( 0, colon ), &value ) == false )
            {
                return false;
            }

            return value == _rest.substr( colon + 2 );
        }

        if( _what == "header_absent" )
        {
            String value;

            return Detail::getHeader( request, _rest, &value ) == false;
        }

        if( _what == "events" )
        {
            return Detail::getEventNames( request.body ) == words;
        }

        if( _what == "ts" )
        {
            bool met = this->checkTimestamp_( words );

            return met;
        }

        if( _what == "repeat" )
        {
            bool met = this->checkRepeat_();

            return met;
        }

        return false;
    }
    //////////////////////////////////////////////////////////////////////////
    const ClientPtr & ScenarioRunner::getClient_()
    {
        if( m_client == nullptr )
        {
            m_client = Helper::makeShared<Client>( m_desc, m_host.makeSend(), m_host.makeSystemClock(), m_host.makeMonotonicClock() );
        }

        return m_client;
    }
    //////////////////////////////////////////////////////////////////////////
    void ScenarioRunner::restart_( uint64_t _milliseconds, String * const _state )
    {
        m_client->save( _state );

        m_client = nullptr;

        m_host.advanceTime( _milliseconds );

        this->getClient_();
    }
    //////////////////////////////////////////////////////////////////////////
    void ScenarioRunner::answerRequest_( const RequestDesc & _request, ResponseDesc * const _response ) const
    {
        if( _request.url == SCENARIO_REGISTER_URL )
        {
            *_response = m_registerAnswer;

            return;
        }

        *_response = m_ingestAnswer;
    }
    //////////////////////////////////////////////////////////////////////////
    bool ScenarioRunner::trackEvent_( const VectorStrings & _words, size_t _first, Timestamp _timestamp )
    {
        VectorParameters parameters;

        for( size_t index = _first + 1; index < _words.size(); ++index )
        {
            ParameterDesc parameter;
            if( Detail::getParameter( _words.at( index ), &parameter ) == false )
            {
                return false;
            }

            parameters.push_back( parameter );
        }

        m_client->track( _words.at( _first ), parameters, _timestamp );

        return true;
    }
    //////////////////////////////////////////////////////////////////////////
    bool ScenarioRunner::setOption_( const String & _name, uint64_t _value )
    {
        if( _name == "crashMonitor" )
        {
            m_desc.crashMonitor = _value != 0;

            return true;
        }

        if( _name == "batchEvents" )
        {
            m_desc.batchEvents = static_cast<size_t>(_value);

            return true;
        }

        if( _name == "maxBatchEvents" )
        {
            m_desc.maxBatchEvents = static_cast<size_t>(_value);

            return true;
        }

        if( _name == "maxQueueEvents" )
        {
            m_desc.maxQueueEvents = static_cast<size_t>(_value);

            return true;
        }

        return false;
    }
    //////////////////////////////////////////////////////////////////////////
    bool ScenarioRunner::checkTimestamp_( const VectorStrings & _words ) const
    {
        const RequestDesc & request = m_host.getRequest( m_host.getRequestCount() - 1 );

        Timestamp timestamp;
        if( Detail::getEventTimestamp( request.body, Detail::getNumber( _words.at( 0 ) ), &timestamp ) == false )
        {
            return false;
        }

        String clock = _words.size() > 2 ? _words.at( 2 ) : String();

        Timestamp now = m_host.getTimestamp();

        if( clock == "server" )
        {
            now = m_host.getServerTimestamp();
        }
        else if( clock == "counter" )
        {
            now = SCENARIO_START_TIMESTAMP + m_host.getMonotonicTimestamp() - SCENARIO_START_MONOTONIC_TIMESTAMP;
        }

        return timestamp + Detail::getNumber( _words.at( 1 ) ) == now;
    }
    //////////////////////////////////////////////////////////////////////////
    bool ScenarioRunner::checkRepeat_() const
    {
        VectorStrings events;

        for( size_t index = 0; index != m_host.getRequestCount(); ++index )
        {
            const RequestDesc & request = m_host.getRequest( index );

            size_t position = request.body.find( SCENARIO_EVENTS_FIELD );

            if( position == String::npos )
            {
                continue;
            }

            events.push_back( request.body.substr( position ) );
        }

        if( events.size() < 2 )
        {
            return false;
        }

        return events.at( events.size() - 1 ) == events.at( events.size() - 2 );
    }
    //////////////////////////////////////////////////////////////////////////
    bool ScenarioRunner::checkStatistics_( const String & _name, uint64_t _value ) const
    {
        StatisticsDesc statistics;
        m_client->getStatistics( &statistics );

        struct FieldDesc
        {
            const Char * name;
            uint64_t value;
        };

        const FieldDesc fields[] = {
            {"queued", statistics.queued},
            {"held", statistics.heldPurchases},
            {"tracked", statistics.tracked},
            {"delivered", statistics.delivered},
            {"refused", statistics.refused},
            {"trimmed", statistics.trimmed},
            {"overflowed", statistics.overflowed},
            {"retries", statistics.retries},
            {"registered", statistics.registered}
        };

        for( const FieldDesc & field : fields )
        {
            if( _name == field.name )
            {
                return field.value == _value;
            }
        }

        return false;
    }
    //////////////////////////////////////////////////////////////////////////
    bool ScenarioRunner::checkInstall_( const String & _what ) const
    {
        String installId;
        m_client->getInstallId( &installId );

        if( _what == "same" )
        {
            return installId == SCENARIO_INSTALL_ID;
        }

        if( _what == "other" )
        {
            return installId != SCENARIO_INSTALL_ID;
        }

        return installId == m_rememberedInstallId;
    }
    //////////////////////////////////////////////////////////////////////////
}

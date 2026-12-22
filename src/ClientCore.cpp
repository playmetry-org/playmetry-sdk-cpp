#include "ClientCore.h"

#include "HexHelper.h"
#include "JsonHelper.h"

#include "Playmetry/Config/Char.h"
#include "Playmetry/Config/Vector.h"

#include <cmath>

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    const Char * const STATE_HEADER = "playmetry-state 2";
    const Char * const STATE_SEQUENCE_PREFIX = "seq ";
    const Char * const STATE_TOKEN_PREFIX = "token ";
    const Char * const STATE_INSTALL_PREFIX = "install ";
    const Char * const STATE_EVENT_PREFIX = "event ";
    const Char * const STATE_PURCHASE_PREFIX = "purchase ";
    const Char * const STATE_CLOCK_DEVICE = "device";
    const Char * const STATE_CLOCK_SERVER = "server";
    const Char * const STATE_EVENT_NEW = "new";
    const Char * const STATE_EVENT_SENT = "sent";
    //////////////////////////////////////////////////////////////////////////
    const size_t INSTALL_TOKEN_MAX_SIZE = 1024;
    const Char * const INSTALL_TOKEN_MARKS = "._-";
    //////////////////////////////////////////////////////////////////////////
    // What the client reads in the server's answers.
    const Char * const ANSWER_TOKEN = "token";
    const Char * const ANSWER_SERVER_TIME = "server_ms";
    const Char * const ANSWER_ACCEPTED = "accepted";
    const Char * const ANSWER_REJECTED = "rejected";
    const Char * const ANSWER_TRIMMED = "trimmed";
    const Char * const ANSWER_PERMANENT = "permanent";
    const Char * const ANSWER_INSTALL_TAKEN = "install_taken";
    const Char * const ANSWER_INSTALL_TOKENS = "install_tokens";
    const Char * const ANSWER_RETRY_AFTER = "retry_after_ms";
    //////////////////////////////////////////////////////////////////////////
    // The events of money. The server's report reads them by these names.
    const Char * const EVENT_PURCHASE = "purchase";
    const Char * const EVENT_AD_REVENUE = "ad_revenue";
    //////////////////////////////////////////////////////////////////////////
    const Char * const PARAMETER_AMOUNT = "amount";
    const Char * const PARAMETER_CURRENCY = "currency";
    const Char * const PARAMETER_PRODUCT_ID = "product_id";
    const Char * const PARAMETER_TRANSACTION_ID = "transaction_id";
    const Char * const PARAMETER_QUANTITY = "quantity";
    const Char * const PARAMETER_NETWORK = "network";
    const Char * const PARAMETER_FORMAT = "format";
    const Char * const PARAMETER_PLACEMENT = "placement";
    const Char * const PARAMETER_AD_UNIT = "ad_unit";
    const Char * const PARAMETER_MEDIATION = "mediation";
    const Char * const PARAMETER_PRECISION = "precision";
    //////////////////////////////////////////////////////////////////////////
    const Char * const VALUE_UNKNOWN = "unknown";
    //////////////////////////////////////////////////////////////////////////
    const Char * const HEADER_CONTENT_TYPE = "Content-Type";
    const Char * const HEADER_CONTENT_TYPE_JSON = "application/json";
    const Char * const HEADER_AUTHORIZATION = "Authorization";
    const Char * const HEADER_AUTHORIZATION_BEARER = "Bearer ";
    const Char * const HEADER_SENT_AT = "X-Playmetry-Sent-At";
    //////////////////////////////////////////////////////////////////////////
    const Char * const CLOCK_DEVICE = "device";
    const Char * const CLOCK_SERVER = "server";
    //////////////////////////////////////////////////////////////////////////
    const int32_t HTTP_STATUS_OK = 200;
    const int32_t HTTP_STATUS_MULTIPLE_CHOICES = 300;
    const int32_t HTTP_STATUS_UNAUTHORIZED = 401;
    const int32_t HTTP_STATUS_NOT_FOUND = 404;
    const int32_t HTTP_STATUS_CONFLICT = 409;
    //////////////////////////////////////////////////////////////////////////
    const uint64_t RETRY_BACKOFF_FACTOR = 2;
    //////////////////////////////////////////////////////////////////////////
    // An answer that disagrees with the known time by less changes nothing.
    const int64_t CLOCK_TOLERANCE_MILLISECONDS = 1000;
    //////////////////////////////////////////////////////////////////////////
    namespace Detail
    {
        //////////////////////////////////////////////////////////////////////////
        static bool isStatusSuccessful( int32_t _status )
        {
            if( _status < HTTP_STATUS_OK )
            {
                return false;
            }

            if( _status >= HTTP_STATUS_MULTIPLE_CHOICES )
            {
                return false;
            }

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        // True when Playmetry itself says that it will never take these bytes.
        // The status alone proves nothing: a proxy, a captive portal or a
        // server in the middle of an update answers 400 and 404 too, and the
        // events must outlive that.
        static bool isPermanentRefusal( const ResponseDesc & _response )
        {
            if( Detail::isStatusSuccessful( _response.status ) == true )
            {
                return false;
            }

            bool permanent;
            if( Helper::readJsonBoolean( _response.body, ANSWER_PERMANENT, &permanent ) == false )
            {
                return false;
            }

            return permanent;
        }
        //////////////////////////////////////////////////////////////////////////
        // A captive portal answers 200 with a page of its own. A host that
        // hands over no body is taken at its word.
        static bool isBatchAccepted( const ResponseDesc & _response, size_t _count )
        {
            if( Detail::isStatusSuccessful( _response.status ) == false )
            {
                return false;
            }

            if( _response.body.empty() == true )
            {
                return true;
            }

            uint64_t accepted = 0;
            uint64_t rejected = 0;
            uint64_t trimmed = 0;

            if( Helper::readJsonNumber( _response.body, ANSWER_ACCEPTED, &accepted ) == false )
            {
                return false;
            }

            if( Helper::hasJsonField( _response.body, ANSWER_REJECTED ) && !Helper::readJsonNumber( _response.body, ANSWER_REJECTED, &rejected ) )
            {
                return false;
            }

            if( Helper::hasJsonField( _response.body, ANSWER_TRIMMED ) && !Helper::readJsonNumber( _response.body, ANSWER_TRIMMED, &trimmed ) )
            {
                return false;
            }

            return accepted <= _count && rejected == _count - accepted && trimmed <= accepted;
        }
        //////////////////////////////////////////////////////////////////////////
        static bool isInstallTaken( const ResponseDesc & _response )
        {
            if( _response.status != HTTP_STATUS_CONFLICT )
            {
                return false;
            }

            bool taken;
            if( Helper::readJsonBoolean( _response.body, ANSWER_INSTALL_TAKEN, &taken ) == false )
            {
                return false;
            }

            return taken;
        }
        //////////////////////////////////////////////////////////////////////////
        static bool isServerWithoutInstallTokens( const ResponseDesc & _response )
        {
            if( _response.status != HTTP_STATUS_NOT_FOUND )
            {
                return false;
            }

            bool tokens;
            if( Helper::readJsonBoolean( _response.body, ANSWER_INSTALL_TOKENS, &tokens ) == false )
            {
                return false;
            }

            if( tokens == true )
            {
                return false;
            }

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        // The server puts the wait into the body too, because the engines on
        // phones keep the headers of an answer to themselves.
        static uint64_t getRetryAfter( const ResponseDesc & _response )
        {
            if( _response.retryAfterMilliseconds != 0 )
            {
                return _response.retryAfterMilliseconds;
            }

            uint64_t retryAfter;
            if( Helper::readJsonNumber( _response.body, ANSWER_RETRY_AFTER, &retryAfter ) == false )
            {
                return 0;
            }

            return retryAfter;
        }
        //////////////////////////////////////////////////////////////////////////
        static bool hasPrefix( StringView _text, StringView _prefix )
        {
            size_t prefixSize = _prefix.size();

            if( _text.size() < prefixSize )
            {
                return false;
            }

            if( _text.compare( 0, prefixSize, _prefix ) != 0 )
            {
                return false;
            }

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        static bool isInstallTokenSymbol( Char _symbol )
        {
            if( _symbol >= 'a' && _symbol <= 'z' )
            {
                return true;
            }

            if( _symbol >= 'A' && _symbol <= 'Z' )
            {
                return true;
            }

            if( _symbol >= '0' && _symbol <= '9' )
            {
                return true;
            }

            StringView marks = INSTALL_TOKEN_MARKS;

            if( marks.find( _symbol ) == StringView::npos )
            {
                return false;
            }

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        // The token is kept in the state one per line and travels in a
        // header, so nothing but plain characters is taken.
        static bool isInstallToken( StringView _token )
        {
            if( _token.empty() == true )
            {
                return false;
            }

            if( _token.size() > INSTALL_TOKEN_MAX_SIZE )
            {
                return false;
            }

            for( Char symbol : _token )
            {
                if( Detail::isInstallTokenSymbol( symbol ) == false )
                {
                    return false;
                }
            }

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        static bool readInstallToken( const ResponseDesc & _response, String * const _token )
        {
            if( Detail::isStatusSuccessful( _response.status ) == false )
            {
                return false;
            }

            String token;
            if( Helper::readJsonText( _response.body, ANSWER_TOKEN, &token ) == false )
            {
                return false;
            }

            if( Detail::isInstallToken( token ) == false )
            {
                return false;
            }

            _token->swap( token );

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        // A random UUID: version 4, variant 1.
        static void writeUniqueId( String * const _out, uint64_t _high, uint64_t _low )
        {
            uint64_t high = (_high & 0xffffffffffff0fffULL) | 0x0000000000004000ULL;
            uint64_t low = (_low & 0x3fffffffffffffffULL) | 0x8000000000000000ULL;

            uint32_t idBytes = 16;
            uint32_t wordBytes = 8;
            uint32_t byteBits = 8;

            for( uint32_t index = 0; index != idBytes; ++index )
            {
                switch( index )
                {
                case 4:
                case 6:
                case 8:
                case 10:
                    {
                        _out->push_back( '-' );
                    }break;
                default:
                    break;
                }

                uint64_t word = index < wordBytes ? high : low;
                uint32_t shift = (wordBytes - 1 - index % wordBytes) * byteBits;
                uint8_t byte = static_cast<uint8_t>((word >> shift) & 0xff);

                Helper::writeHexByte( _out, byte );
            }
        }
        //////////////////////////////////////////////////////////////////////////
        static void writeEventParameters( String * const _out, const VectorParameters & _parameters )
        {
            _out->push_back( '{' );

            bool first = true;

            for( const ParameterDesc & parameter : _parameters )
            {
                if( first == false )
                {
                    _out->push_back( ',' );
                }

                first = false;

                Helper::writeJsonText( _out, parameter.name );

                _out->push_back( ':' );

                Helper::writeJsonValue( _out, parameter.value );
            }

            _out->push_back( '}' );
        }
        //////////////////////////////////////////////////////////////////////////
        static void addParameter( VectorParameters * const _parameters, StringView _name, const Value & _value )
        {
            ParameterDesc parameter;
            parameter.name = _name;
            parameter.value = _value;

            _parameters->push_back( parameter );
        }
        //////////////////////////////////////////////////////////////////////////
        static void addOptionalParameter( VectorParameters * const _parameters, StringView _name, const String & _text )
        {
            if( _text.empty() == true )
            {
                return;
            }

            Detail::addParameter( _parameters, _name, _text );
        }
        //////////////////////////////////////////////////////////////////////////
        static void addKnownParameter( VectorParameters * const _parameters, StringView _name, const String & _text )
        {
            if( _text.empty() == true )
            {
                Detail::addParameter( _parameters, _name, VALUE_UNKNOWN );

                return;
            }

            Detail::addParameter( _parameters, _name, _text );
        }
        //////////////////////////////////////////////////////////////////////////
        static void addHeader( RequestDesc * const _request, StringView _name, StringView _value )
        {
            HeaderDesc header;
            header.name = _name;
            header.value = _value;

            _request->headers.push_back( header );
        }
        //////////////////////////////////////////////////////////////////////////
        static void addAuthorization( RequestDesc * const _request, const String & _token )
        {
            if( _token.empty() == true )
            {
                return;
            }

            String authorization = HEADER_AUTHORIZATION_BEARER;
            authorization.append( _token );

            Detail::addHeader( _request, HEADER_AUTHORIZATION, authorization );
        }
        //////////////////////////////////////////////////////////////////////////
        static bool popStateLine( StringView * const _state, StringView * const _line )
        {
            if( _state->empty() == true )
            {
                return false;
            }

            size_t lineSize = _state->find( '\n' );

            if( lineSize == StringView::npos )
            {
                *_line = *_state;

                _state->remove_prefix( _state->size() );

                return true;
            }

            *_line = _state->substr( 0, lineSize );

            _state->remove_prefix( lineSize + 1 );

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        static bool readStateSequence( StringView _line, uint64_t * const _sequence )
        {
            if( Detail::hasPrefix( _line, STATE_SEQUENCE_PREFIX ) == false )
            {
                return false;
            }

            StringView prefix = STATE_SEQUENCE_PREFIX;
            StringView digits = _line.substr( prefix.size() );

            if( Helper::readNumber( digits, _sequence ) == false )
            {
                return false;
            }

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        static StringView popStateWord( StringView * const _line )
        {
            size_t wordSize = _line->find( ' ' );

            if( wordSize == StringView::npos )
            {
                StringView last = *_line;

                _line->remove_prefix( _line->size() );

                return last;
            }

            StringView word = _line->substr( 0, wordSize );

            _line->remove_prefix( wordSize + 1 );

            return word;
        }
        //////////////////////////////////////////////////////////////////////////
        static bool isEventJson( StringView _json )
        {
            size_t emptyObjectSize = 2;

            if( _json.size() <= emptyObjectSize )
            {
                return false;
            }

            if( _json.front() != '{' )
            {
                return false;
            }

            if( _json.back() != '}' )
            {
                return false;
            }

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        static const Char * getStateClock( EClockType _clock )
        {
            const Char * clock = _clock == ECT_SERVER ? STATE_CLOCK_SERVER : STATE_CLOCK_DEVICE;

            return clock;
        }
        //////////////////////////////////////////////////////////////////////////
        static bool readStateClock( StringView _word, EClockType * const _clock )
        {
            if( _word == STATE_CLOCK_SERVER )
            {
                *_clock = ECT_SERVER;

                return true;
            }

            if( _word == STATE_CLOCK_DEVICE )
            {
                *_clock = ECT_DEVICE;

                return true;
            }

            return false;
        }
        //////////////////////////////////////////////////////////////////////////
        static void writeStateEvent( String * const _out, const EventDesc & _event )
        {
            const Char * clock = Detail::getStateClock( _event.moment.clock );
            const Char * travel = _event.sent == true ? STATE_EVENT_SENT : STATE_EVENT_NEW;

            _out->append( STATE_EVENT_PREFIX );
            _out->append( clock );
            _out->push_back( ' ' );
            _out->append( travel );
            _out->push_back( ' ' );
            Helper::writeJsonNumber( _out, _event.moment.timestamp );
            _out->push_back( ' ' );
            _out->append( _event.json );
            // Raw tabs are always escaped in compact JSON.
            _out->push_back( '\t' );
            _out->append( _event.release );
            _out->push_back( '\n' );
        }
        //////////////////////////////////////////////////////////////////////////
        static bool readStateEvent( StringView _line, EventDesc * const _event )
        {
            if( Detail::hasPrefix( _line, STATE_EVENT_PREFIX ) == false )
            {
                return false;
            }

            StringView prefix = STATE_EVENT_PREFIX;
            StringView rest = _line.substr( prefix.size() );

            StringView clock = Detail::popStateWord( &rest );
            StringView travel = Detail::popStateWord( &rest );
            StringView timestamp = Detail::popStateWord( &rest );

            if( Detail::readStateClock( clock, &_event->moment.clock ) == false )
            {
                return false;
            }

            if( travel == STATE_EVENT_SENT )
            {
                _event->sent = true;
            }
            else if( travel == STATE_EVENT_NEW )
            {
                _event->sent = false;
            }
            else
            {
                return false;
            }

            if( Helper::readNumber( timestamp, &_event->moment.timestamp ) == false )
            {
                return false;
            }

            size_t separator = rest.find( '\t' );

            if( separator != StringView::npos )
            {
                _event->release = rest.substr( separator + 1 );
                rest = rest.substr( 0, separator );
            }

            if( Detail::isEventJson( rest ) == false )
            {
                return false;
            }

            _event->json = rest;

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        // The texts come from a store and may have any characters, so they
        // are kept as digits: a space or a line break must not cut the line.
        static void writeStatePurchase( String * const _out, const HeldPurchaseDesc & _held )
        {
            const Char * clock = Detail::getStateClock( _held.moment.clock );
            uint64_t quantity = _held.purchase.quantity;

            _out->append( STATE_PURCHASE_PREFIX );
            _out->append( clock );
            _out->push_back( ' ' );
            Helper::writeJsonNumber( _out, _held.moment.timestamp );
            _out->push_back( ' ' );
            Helper::writeJsonNumber( _out, quantity );
            _out->push_back( ' ' );
            Helper::writeHexText( _out, _held.purchase.transactionId );
            _out->push_back( ' ' );
            Helper::writeHexText( _out, _held.purchase.productId );
            _out->push_back( '\n' );
        }
        //////////////////////////////////////////////////////////////////////////
        static bool readStatePurchase( StringView _line, HeldPurchaseDesc * const _held )
        {
            if( Detail::hasPrefix( _line, STATE_PURCHASE_PREFIX ) == false )
            {
                return false;
            }

            StringView prefix = STATE_PURCHASE_PREFIX;
            StringView rest = _line.substr( prefix.size() );

            StringView clock = Detail::popStateWord( &rest );
            StringView timestamp = Detail::popStateWord( &rest );
            StringView quantityDigits = Detail::popStateWord( &rest );
            StringView transactionId = Detail::popStateWord( &rest );
            StringView productId = Detail::popStateWord( &rest );

            if( Detail::readStateClock( clock, &_held->moment.clock ) == false )
            {
                return false;
            }

            if( Helper::readNumber( timestamp, &_held->moment.timestamp ) == false )
            {
                return false;
            }

            uint64_t quantity;
            if( Helper::readNumber( quantityDigits, &quantity ) == false )
            {
                return false;
            }

            if( quantity == 0 || quantity > UINT32_MAX )
            {
                return false;
            }

            _held->purchase.quantity = static_cast<uint32_t>(quantity);

            if( Helper::readHexText( transactionId, &_held->purchase.transactionId ) == false )
            {
                return false;
            }

            if( Helper::readHexText( productId, &_held->purchase.productId ) == false )
            {
                return false;
            }

            if( _held->purchase.transactionId.empty() == true || _held->purchase.productId.empty() == true )
            {
                return false;
            }

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        static bool readStateToken( StringView _line, StringView * const _token )
        {
            if( Detail::hasPrefix( _line, STATE_TOKEN_PREFIX ) == false )
            {
                return false;
            }

            StringView prefix = STATE_TOKEN_PREFIX;
            StringView token = _line.substr( prefix.size() );

            if( Detail::isInstallToken( token ) == false )
            {
                return false;
            }

            *_token = token;

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        // The id the client took instead of the host's, and the host's one it
        // stands for: when the host changes its mind, the replacement is void.
        static bool readStateInstall( StringView _line, StringView * const _installId, StringView * const _hostInstallId )
        {
            if( Detail::hasPrefix( _line, STATE_INSTALL_PREFIX ) == false )
            {
                return false;
            }

            StringView prefix = STATE_INSTALL_PREFIX;
            StringView rest = _line.substr( prefix.size() );

            StringView installId = Detail::popStateWord( &rest );

            if( Detail::isInstallToken( installId ) == false )
            {
                return false;
            }

            *_installId = installId;
            *_hostInstallId = rest;

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
    }
    //////////////////////////////////////////////////////////////////////////
    ClientCore::ClientCore( const ClientDesc & _desc, const LambdaSend & _send, const LambdaClock & _systemClock, const LambdaClock & _monotonicClock )
        : m_desc( _desc )
        , m_send( _send )
        , m_systemClock( _systemClock )
        , m_monotonicClock( _monotonicClock )
        , m_clock( ECT_DEVICE )
        , m_deviceOffset( 0 )
        , m_serverOffset( 0 )
        , m_sentCount( 0 )
        , m_sequence( 0 )
        , m_requestId( 0 )
        , m_requestBegin( 0 )
        , m_waitingSince( 0 )
        , m_nextAttempt( 0 )
        , m_backoff( 0 )
        , m_flushRequested( false )
        , m_consent( true )
        , m_changed( false )
        , m_installTokenUsable( false )
        , m_installTokenFresh( false )
        , m_registering( false )
        , m_buildTokenFallback( false )
    {
        Timestamp system = m_systemClock();
        Timestamp monotonic = m_monotonicClock();

        // The date of the device is read once. From here on only the counter
        // moves the time, so a player who changes the date changes nothing.
        m_deviceOffset = static_cast<int64_t>(system) - static_cast<int64_t>(monotonic);
    }
    //////////////////////////////////////////////////////////////////////////
    ClientCore::~ClientCore()
    {
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::setSessionId( StringView _sessionId )
    {
        MutexScope scope( m_mutex );

        m_desc.sessionId = _sessionId;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::getSessionId( String * const _sessionId ) const
    {
        MutexScope scope( m_mutex );

        *_sessionId = m_desc.sessionId;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::setConfigSplitIds( StringView _json )
    {
        MutexScope scope( m_mutex );

        m_configSplitIds = _json;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::setUserId( StringView _userId )
    {
        MutexScope scope( m_mutex );

        m_desc.userId = _userId;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::getInstallId( String * const _installId ) const
    {
        MutexScope scope( m_mutex );

        *_installId = this->getInstallId_();
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::getStatistics( StatisticsDesc * const _statistics ) const
    {
        MutexScope scope( m_mutex );

        *_statistics = m_statistics;

        const VectorHeldPurchases & held = m_purchaseKeeper.getHeldPurchases();

        _statistics->queued = m_queue.size();
        _statistics->heldPurchases = held.size();
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::track( StringView _name, const VectorParameters & _parameters, Timestamp _timestamp )
    {
        MutexScope scope( m_mutex );

        if( m_consent == false )
        {
            return;
        }

        Timestamp monotonic = m_monotonicClock();

        MomentDesc moment;
        moment.timestamp = this->getEventTimestamp_( _timestamp, monotonic );
        moment.clock = m_clock;

        if( _timestamp == 0 && m_configSplitIds.empty() == false )
        {
            for( const ParameterDesc & parameter : _parameters )
            {
                if( parameter.name == "config_split_ids" )
                {
                    this->addEvent_( _name, _parameters, moment, monotonic );
                    return;
                }
            }

            VectorParameters fields = _parameters;
            Detail::addParameter( &fields, "config_split_ids", m_configSplitIds );
            this->addEvent_( _name, fields, moment, monotonic );
            return;
        }

        this->addEvent_( _name, _parameters, moment, monotonic );
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::process( bool _flush )
    {
        RequestDesc request;
        bool registration = false;
        uint64_t requestId = 0;
        if( this->prepareRequest_( _flush, &request, &registration, &requestId ) == false )
        {
            return;
        }

        ClientCoreWeakPtr weak = this->weak_from_this();

        // Outside the lock: the host may answer before send returns.
        m_send( request, [weak, registration, requestId]( const ResponseDesc & _response )
        {
            ClientCorePtr core = weak.lock();

            if( core == nullptr )
            {
                return;
            }

            core->completeRequest_( registration, requestId, _response );
        } );
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::setProduct( const ProductDesc & _product )
    {
        MutexScope scope( m_mutex );

        if( m_purchaseKeeper.setProduct( _product ) == false )
        {
            return;
        }

        Timestamp monotonic = m_monotonicClock();

        this->addPricedPurchases_( monotonic );
    }
    //////////////////////////////////////////////////////////////////////////
    bool ClientCore::trackPurchase( const PurchaseDesc & _purchase )
    {
        if( _purchase.transactionId.empty() == true )
        {
            return false;
        }

        if( _purchase.productId.empty() == true )
        {
            return false;
        }

        if( _purchase.quantity == 0 )
        {
            return false;
        }

        MutexScope scope( m_mutex );

        if( m_consent == false )
        {
            return false;
        }

        if( m_purchaseKeeper.registerPurchase( _purchase ) == false )
        {
            return false;
        }

        Timestamp monotonic = m_monotonicClock();

        HeldPurchaseDesc held;
        held.moment.timestamp = this->getTimestamp_( m_clock, monotonic );
        held.moment.clock = m_clock;
        held.purchase = _purchase;

        m_purchaseKeeper.holdPurchase( held );

        m_changed = true;

        this->addPricedPurchases_( monotonic );

        return true;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::trackAdRevenue( const AdRevenueDesc & _revenue )
    {
        // Mediations answer with -1 when they do not know the price. The ad
        // was shown all the same.
        double amount = _revenue.amount;

        if( std::isfinite( amount ) == false || amount < 0.0 )
        {
            amount = 0.0;
        }

        VectorParameters parameters;
        Detail::addParameter( &parameters, PARAMETER_AMOUNT, amount );
        Detail::addParameter( &parameters, PARAMETER_CURRENCY, _revenue.currency );
        Detail::addKnownParameter( &parameters, PARAMETER_NETWORK, _revenue.network );
        Detail::addKnownParameter( &parameters, PARAMETER_FORMAT, _revenue.format );
        Detail::addOptionalParameter( &parameters, PARAMETER_PLACEMENT, _revenue.placement );
        Detail::addOptionalParameter( &parameters, PARAMETER_AD_UNIT, _revenue.adUnit );
        Detail::addOptionalParameter( &parameters, PARAMETER_MEDIATION, _revenue.mediation );
        Detail::addOptionalParameter( &parameters, PARAMETER_PRECISION, _revenue.precision );

        this->track( EVENT_AD_REVENUE, parameters, 0 );
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::setActive( bool _active )
    {
        MutexScope scope( m_mutex );
        m_active = _active;
        this->updateActivity_();
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::updateActivity_()
    {
        if( m_consent == false || m_active == m_measuring )
        {
            return;
        }

        Timestamp now = m_monotonicClock();
        Timestamp elapsed = now >= m_lastTransition ? now - m_lastTransition : 0;
        MomentDesc moment;
        moment.timestamp = this->getEventTimestamp_( 0, now );
        moment.clock = m_clock;
        VectorParameters params;

        if( m_active )
        {
            bool first = !m_hadActivity || elapsed > 600000;
            if( first && (m_hadActivity || m_desc.sessionId.empty()) )
            {
                m_desc.sessionId.clear();
                uint64_t high = m_randomizer.getRandom();
                uint64_t low = m_randomizer.getRandom();
                Detail::writeUniqueId( &m_desc.sessionId, high, low );
            }

            Detail::addParameter( &params, "new_session", first );
            if( m_desc.crashMonitor )
            {
                Detail::addParameter( &params, "crash_monitor", true );
            }
            if( m_configSplitIds.empty() == false )
            {
                Detail::addParameter( &params, "config_split_ids", m_configSplitIds );
            }
            this->addEvent_( "pm_focus", params, moment, now );
            m_hadActivity = true;
        }
        else
        {
            Detail::addParameter( &params, "duration_ms", elapsed );
            if( m_configSplitIds.empty() == false )
            {
                Detail::addParameter( &params, "config_split_ids", m_configSplitIds );
            }
            this->addEvent_( "pm_blur", params, moment, now );
        }

        m_measuring = m_active;
        m_lastTransition = now;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::setConsent( bool _consent )
    {
        MutexScope scope( m_mutex );

        if( m_consent == _consent )
        {
            return;
        }

        m_consent = _consent;

        if( _consent == true )
        {
            this->updateActivity_();
            return;
        }

        m_measuring = false;
        m_hadActivity = false;
        m_queue.clear();
        m_purchaseKeeper.clearHeldPurchases();

        // The answer to the request in the air has nothing left to confirm.
        ++m_requestId;

        m_registering = false;
        m_sentCount = 0;
        m_flushRequested = false;

        m_changed = true;
    }
    //////////////////////////////////////////////////////////////////////////
    bool ClientCore::hasUnsavedChanges() const
    {
        MutexScope scope( m_mutex );

        return m_changed;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::save( String * const _state )
    {
        MutexScope scope( m_mutex );

        _state->clear();

        _state->append( STATE_HEADER );
        _state->push_back( '\n' );

        _state->append( STATE_SEQUENCE_PREFIX );
        Helper::writeJsonNumber( _state, m_sequence );
        _state->push_back( '\n' );

        if( m_installId.empty() == false )
        {
            String hostInstallId;
            Helper::writeJsonText( &hostInstallId, m_desc.installId );

            _state->append( STATE_INSTALL_PREFIX );
            _state->append( m_installId );
            _state->push_back( ' ' );
            _state->append( hostInstallId );
            _state->push_back( '\n' );
        }

        if( m_installToken.empty() == false )
        {
            _state->append( STATE_TOKEN_PREFIX );
            _state->append( m_installToken );
            _state->push_back( '\n' );
        }

        for( const EventDesc & event : m_queue )
        {
            Detail::writeStateEvent( _state, event );
        }

        const VectorHeldPurchases & purchases = m_purchaseKeeper.getHeldPurchases();

        for( const HeldPurchaseDesc & held : purchases )
        {
            Detail::writeStatePurchase( _state, held );
        }

        m_changed = false;
    }
    //////////////////////////////////////////////////////////////////////////
    bool ClientCore::restore( StringView _state )
    {
        StringView state = _state;

        StringView headerLine;
        if( Detail::popStateLine( &state, &headerLine ) == false )
        {
            return false;
        }

        if( headerLine != STATE_HEADER )
        {
            return false;
        }

        StringView sequenceLine;
        if( Detail::popStateLine( &state, &sequenceLine ) == false )
        {
            return false;
        }

        uint64_t sequence;
        if( Detail::readStateSequence( sequenceLine, &sequence ) == false )
        {
            return false;
        }

        VectorEvents events;
        VectorHeldPurchases purchases;
        StringView installToken;
        StringView installId;
        StringView hostInstallId;

        // A line that is none of these is skipped: one damaged line must not
        // cost the rest of the queue.
        StringView line;
        while( Detail::popStateLine( &state, &line ) == true )
        {
            EventDesc event;
            if( Detail::readStateEvent( line, &event ) == true )
            {
                events.push_back( event );

                continue;
            }

            HeldPurchaseDesc held;
            if( Detail::readStatePurchase( line, &held ) == true )
            {
                purchases.push_back( held );

                continue;
            }

            if( Detail::readStateInstall( line, &installId, &hostInstallId ) == true )
            {
                continue;
            }

            StringView lineToken;
            if( Detail::readStateToken( line, &lineToken ) == false )
            {
                continue;
            }

            installToken = lineToken;
        }

        MutexScope scope( m_mutex );

        // A late restore must put new, unsent hits behind the saved counter.
        // Match the exact field in the JSON we generated, before any params.
        for( EventDesc & event : m_queue )
        {
            if( event.sent || sequence == 0 || sequence == UINT64_MAX )
            {
                continue;
            }

            StringView marker = ",\"seq\":";
            size_t start = event.json.find( marker );

            if( start == String::npos )
            {
                continue;
            }

            start += marker.size();
            size_t end = event.json.find( ',', start );

            if( end != String::npos )
            {
                String digits;
                Helper::writeJsonNumber( &digits, ++sequence );
                event.json.replace( start, end - start, digits );
            }
        }

        if( sequence > m_sequence )
        {
            m_sequence = sequence;
        }

        this->restoreInstall_( installId, hostInstallId, installToken );

        if( m_consent == false )
        {
            // The player has said no since the last launch, so what that
            // launch left behind is not taken back.
            m_changed = true;

            return true;
        }

        Timestamp monotonic = m_monotonicClock();

        this->restoreEvents_( events, monotonic );
        this->restorePurchases_( purchases, monotonic );

        return true;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::restoreEvents_( VectorEvents & _events, Timestamp _monotonic )
    {
        if( _events.empty() == true )
        {
            return;
        }

        if( m_clock == ECT_SERVER )
        {
            // The server's time is already known here, and it was not when
            // these events were queued.
            Timestamp now = this->getTimestamp_( ECT_SERVER, _monotonic );

            int64_t shift = m_serverOffset - m_deviceOffset;

            for( EventDesc & event : _events )
            {
                this->moveEventToServerClock_( &event, shift, now );
            }
        }

        if( m_queue.size() == m_sentCount )
        {
            m_waitingSince = _monotonic;
        }

        // Older events go first: behind the request in the air, in front of
        // everything tracked since the start.
        DequeEvents::difference_type sentCount = static_cast<DequeEvents::difference_type>(m_sentCount);
        DequeEvents::iterator position = m_queue.begin() + sentCount;

        m_queue.insert( position, _events.begin(), _events.end() );

        this->trimQueue_();
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::restorePurchases_( VectorHeldPurchases & _purchases, Timestamp _monotonic )
    {
        Timestamp now = this->getTimestamp_( ECT_SERVER, _monotonic );

        int64_t shift = m_serverOffset - m_deviceOffset;

        for( HeldPurchaseDesc & held : _purchases )
        {
            if( m_purchaseKeeper.registerPurchase( held.purchase ) == false )
            {
                // The store has already repeated it since the start.
                continue;
            }

            if( m_clock == ECT_SERVER )
            {
                this->moveToServerClock_( &held.moment, shift, now );
            }

            m_purchaseKeeper.holdPurchase( held );
        }

        this->addPricedPurchases_( _monotonic );
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::addEvent_( StringView _name, const VectorParameters & _parameters, const MomentDesc & _moment, Timestamp _monotonic )
    {
        uint64_t idHigh = m_randomizer.getRandom();
        uint64_t idLow = m_randomizer.getRandom();

        ++m_sequence;

        if( m_queue.size() == m_sentCount )
        {
            m_waitingSince = _monotonic;
        }

        EventDesc & event = m_queue.emplace_back();

        event.moment = _moment;
        Helper::writeJsonField( &event.release, "app_version", m_desc.appVersion );
        Helper::writeJsonField( &event.release, "build", m_desc.build );
        Helper::writeJsonField( &event.release, "plan", m_desc.plan );

        String & json = event.json;

        json.append( "{\"id\":\"" );
        Detail::writeUniqueId( &json, idHigh, idLow );
        json.append( "\",\"name\":" );
        Helper::writeJsonText( &json, _name );
        json.append( ",\"seq\":" );
        Helper::writeJsonNumber( &json, m_sequence );
        Helper::writeJsonField( &json, "session_id", m_desc.sessionId );
        Helper::writeJsonField( &json, "user_id", m_desc.userId );
        json.append( ",\"params\":" );
        Detail::writeEventParameters( &json, _parameters );
        json.push_back( '}' );

        ++m_statistics.tracked;

        m_changed = true;

        this->trimQueue_();
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::addPurchase_( const HeldPurchaseDesc & _held, const ProductDesc & _product, Timestamp _monotonic )
    {
        double quantity = static_cast<double>(_held.purchase.quantity);
        double amount = _product.price * quantity;

        VectorParameters parameters;
        Detail::addParameter( &parameters, PARAMETER_AMOUNT, amount );
        Detail::addParameter( &parameters, PARAMETER_CURRENCY, _product.currency );
        Detail::addParameter( &parameters, PARAMETER_PRODUCT_ID, _held.purchase.productId );
        Detail::addParameter( &parameters, PARAMETER_TRANSACTION_ID, _held.purchase.transactionId );
        Detail::addParameter( &parameters, PARAMETER_QUANTITY, _held.purchase.quantity );

        this->addEvent_( EVENT_PURCHASE, parameters, _held.moment, _monotonic );

        // Money does not wait for a full batch.
        m_flushRequested = true;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::addPricedPurchases_( Timestamp _monotonic )
    {
        HeldPurchaseDesc held;
        ProductDesc product;
        while( m_purchaseKeeper.popPricedPurchase( &held, &product ) == true )
        {
            this->addPurchase_( held, product, _monotonic );
        }
    }
    //////////////////////////////////////////////////////////////////////////
    const String & ClientCore::getInstallId_() const
    {
        if( m_installId.empty() == false )
        {
            return m_installId;
        }

        return m_desc.installId;
    }
    //////////////////////////////////////////////////////////////////////////
    Timestamp ClientCore::getTimestamp_( EClockType _clock, Timestamp _monotonic ) const
    {
        int64_t offset = _clock == ECT_SERVER ? m_serverOffset : m_deviceOffset;

        int64_t timestamp = static_cast<int64_t>(_monotonic) + offset;

        if( timestamp < 0 )
        {
            return 0;
        }

        return static_cast<Timestamp>(timestamp);
    }
    //////////////////////////////////////////////////////////////////////////
    Timestamp ClientCore::getEventTimestamp_( Timestamp _hostTimestamp, Timestamp _monotonic ) const
    {
        Timestamp now = this->getTimestamp_( m_clock, _monotonic );

        if( _hostTimestamp == 0 )
        {
            return now;
        }

        // The host speaks in the date of the device, which may be anything.
        // What can be trusted is how long ago the event happened by it.
        Timestamp system = m_systemClock();

        if( _hostTimestamp >= system )
        {
            return now;
        }

        Timestamp age = system - _hostTimestamp;

        if( age > now )
        {
            return now;
        }

        return now - age;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::synchronizeClock_( const ResponseDesc & _response, Timestamp _monotonic )
    {
        uint64_t serverTimestamp;
        if( Helper::readJsonNumber( _response.body, ANSWER_SERVER_TIME, &serverTimestamp ) == false )
        {
            return;
        }

        if( serverTimestamp == 0 || serverTimestamp > INT64_MAX )
        {
            return;
        }

        // The server looked at its clock somewhere between the moment the
        // request left and the moment the answer came.
        int64_t server = static_cast<int64_t>(serverTimestamp);
        int64_t lowest = server - static_cast<int64_t>(_monotonic);
        int64_t highest = server - static_cast<int64_t>(m_requestBegin);
        int64_t middle = lowest + (highest - lowest) / 2;

        if( m_clock == ECT_SERVER )
        {
            if( m_serverOffset >= lowest - CLOCK_TOLERANCE_MILLISECONDS && m_serverOffset <= highest + CLOCK_TOLERANCE_MILLISECONDS )
            {
                return;
            }

            // The counter fell behind or the server's clock was corrected.
            // The events stamped before keep what they have.
            m_serverOffset = middle;

            return;
        }

        m_serverOffset = middle;
        m_clock = ECT_SERVER;

        int64_t shift = m_serverOffset - m_deviceOffset;

        Timestamp now = this->getTimestamp_( ECT_SERVER, _monotonic );

        for( EventDesc & event : m_queue )
        {
            this->moveEventToServerClock_( &event, shift, now );
        }

        VectorHeldPurchases & purchases = m_purchaseKeeper.getHeldPurchases();

        for( HeldPurchaseDesc & held : purchases )
        {
            this->moveToServerClock_( &held.moment, shift, now );
        }

        m_changed = true;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::moveToServerClock_( MomentDesc * const _moment, int64_t _shift, Timestamp _now ) const
    {
        if( _moment->clock == ECT_SERVER )
        {
            return;
        }

        int64_t now = static_cast<int64_t>(_now);
        int64_t timestamp = static_cast<int64_t>(_moment->timestamp) + _shift;

        // An event of the last launch may carry a date that was wrong then
        // and is right now. It happened before this moment in any case.
        if( timestamp > now || timestamp < 0 )
        {
            timestamp = now;
        }

        _moment->timestamp = static_cast<Timestamp>(timestamp);
        _moment->clock = ECT_SERVER;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::moveEventToServerClock_( EventDesc * const _event, int64_t _shift, Timestamp _now ) const
    {
        if( _event->sent == true )
        {
            return;
        }

        this->moveToServerClock_( &_event->moment, _shift, _now );
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::restoreInstall_( StringView _installId, StringView _hostInstallId, StringView _installToken )
    {
        if( _installId.empty() == false && m_installId.empty() == true )
        {
            String hostInstallId;
            Helper::writeJsonText( &hostInstallId, m_desc.installId );

            if( _hostInstallId == hostInstallId )
            {
                m_installId = _installId;
            }
        }

        if( _installToken.empty() == true )
        {
            return;
        }

        if( m_installToken.empty() == false )
        {
            return;
        }

        // Taken on trust. If it has expired meanwhile, the first 401 sends
        // the client to register again.
        m_installToken = _installToken;
        m_installTokenUsable = true;
        m_installTokenFresh = false;
    }
    //////////////////////////////////////////////////////////////////////////
    bool ClientCore::prepareRequest_( bool _flush, RequestDesc * const _request, bool * const _registration, uint64_t * const _requestId )
    {
        MutexScope scope( m_mutex );

        if( m_queue.empty() == true )
        {
            return false;
        }

        if( _flush == true )
        {
            // Remembered, so that the flush survives a request in the air
            // and a pause after a failure.
            m_flushRequested = true;
        }

        Timestamp monotonic = m_monotonicClock();

        if( this->isRequestInTheAir_() == true )
        {
            if( this->abandonRequest_( monotonic ) == false )
            {
                return false;
            }
        }

        if( monotonic < m_nextAttempt )
        {
            return false;
        }

        if( this->isBatchDue_( monotonic ) == false )
        {
            return false;
        }

        ++m_requestId;

        m_requestBegin = monotonic;

        *_requestId = m_requestId;

        if( this->isRegistrationRequired_() == true )
        {
            // Nothing can be sent before the server knows this install. The
            // events wait in the queue meanwhile.
            this->makeRegistrationRequest_( _request );

            *_registration = true;

            return true;
        }

        this->makeBatchRequest_( monotonic, _request );

        *_registration = false;

        return true;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::completeRequest_( bool _registration, uint64_t _requestId, const ResponseDesc & _response )
    {
        if( this->completeResponse_( _registration, _requestId, _response ) == false )
        {
            return;
        }

        // A token has just arrived, or has just run out: the batch that was
        // due is still due, so it does not wait for the next tick.
        this->process( false );
    }
    //////////////////////////////////////////////////////////////////////////
    bool ClientCore::completeResponse_( bool _registration, uint64_t _requestId, const ResponseDesc & _response )
    {
        MutexScope scope( m_mutex );

        if( _requestId != m_requestId )
        {
            // The client stopped waiting for this answer.
            return false;
        }

        if( this->isRequestInTheAir_() == false )
        {
            // The host answered twice.
            return false;
        }

        Timestamp monotonic = m_monotonicClock();

        m_statistics.lastStatus = _response.status;

        this->synchronizeClock_( _response, monotonic );

        if( _registration == true )
        {
            bool proceed = this->completeRegistration_( _response, monotonic );

            return proceed;
        }

        bool proceed = this->completeBatch_( _response, monotonic );

        return proceed;
    }
    //////////////////////////////////////////////////////////////////////////
    bool ClientCore::isRequestInTheAir_() const
    {
        if( m_registering == true )
        {
            return true;
        }

        if( m_sentCount != 0 )
        {
            return true;
        }

        return false;
    }
    //////////////////////////////////////////////////////////////////////////
    bool ClientCore::abandonRequest_( Timestamp _monotonic )
    {
        Timestamp waited = _monotonic - m_requestBegin;

        if( waited < m_desc.responseTimeoutMilliseconds )
        {
            return false;
        }

        // The host promised one answer and never gave it. Waiting further
        // would keep the client silent until the game restarts. An answer
        // that comes later is recognised by its number and ignored.
        m_registering = false;
        m_sentCount = 0;

        ResponseDesc silence;

        m_statistics.lastStatus = silence.status;

        this->scheduleRetry_( silence, _monotonic );

        return true;
    }
    //////////////////////////////////////////////////////////////////////////
    bool ClientCore::isBatchDue_( Timestamp _monotonic ) const
    {
        if( m_flushRequested == true )
        {
            return true;
        }

        if( m_queue.size() >= m_desc.batchEvents )
        {
            return true;
        }

        Timestamp waited = _monotonic - m_waitingSince;

        if( waited < m_desc.flushIntervalMilliseconds )
        {
            return false;
        }

        return true;
    }
    //////////////////////////////////////////////////////////////////////////
    bool ClientCore::isRegistrationRequired_() const
    {
        if( m_desc.registerUrl.empty() == true )
        {
            return false;
        }

        if( m_installTokenUsable == true )
        {
            return false;
        }

        return true;
    }
    //////////////////////////////////////////////////////////////////////////
    bool ClientCore::isInstallTokenRejected_( int32_t _status ) const
    {
        if( _status != HTTP_STATUS_UNAUTHORIZED )
        {
            return false;
        }

        if( m_desc.registerUrl.empty() == true )
        {
            return false;
        }

        if( m_installTokenUsable == false )
        {
            return false;
        }

        return true;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::makeRegistrationRequest_( RequestDesc * const _request )
    {
        String & body = _request->body;

        body.append( "{\"sdk\":" );
        Helper::writeJsonText( &body, m_desc.sdk );
        Helper::writeJsonField( &body, "project", m_desc.project );
        Helper::writeJsonField( &body, "install_id", this->getInstallId_() );
        // A token of this install, even a stale one, makes this a renewal
        // and not one more new install from the address.
        Helper::writeJsonField( &body, "previous", m_installToken );
        Helper::writeJsonField( &body, "platform", m_desc.platform );
        Helper::writeJsonField( &body, "app_version", m_desc.appVersion );
        Helper::writeJsonField( &body, "build", m_desc.build );
        body.push_back( '}' );

        _request->url = m_desc.registerUrl;

        Detail::addHeader( _request, HEADER_CONTENT_TYPE, HEADER_CONTENT_TYPE_JSON );
        Detail::addAuthorization( _request, m_desc.token );

        m_registering = true;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::makeBatchRequest_( Timestamp _monotonic, RequestDesc * const _request )
    {
        const EventDesc & front = m_queue.front();

        EClockType clock = front.moment.clock;

        String & body = _request->body;

        body.append( "{\"sdk\":" );
        Helper::writeJsonText( &body, m_desc.sdk );
        Helper::writeJsonField( &body, "project", m_desc.project );
        Helper::writeJsonField( &body, "environment", m_desc.environment );
        Helper::writeJsonField( &body, "install_id", this->getInstallId_() );
        Helper::writeJsonField( &body, "platform", m_desc.platform );
        Helper::writeJsonField( &body, "os_version", m_desc.osVersion );
        Helper::writeJsonField( &body, "device_model", m_desc.deviceModel );
        Helper::writeJsonField( &body, "locale", m_desc.locale );
        body.append( front.release );
        Helper::writeJsonField( &body, "clock", clock == ECT_SERVER ? CLOCK_SERVER : CLOCK_DEVICE );
        body.append( ",\"events\":[" );

        size_t count = 0;

        for( EventDesc & event : m_queue )
        {
            if( count == m_desc.maxBatchEvents )
            {
                break;
            }

            if( event.moment.clock != clock || event.release != front.release )
            {
                // One batch, one clock: the rest goes with the next one.
                break;
            }

            // An event larger than the limit still goes, alone: holding it
            // back would block the queue behind it for good.
            if( count != 0 && body.size() + event.json.size() > m_desc.maxBatchBytes )
            {
                break;
            }

            if( count != 0 )
            {
                body.push_back( ',' );
            }

            StringView json = event.json;

            body.append( "{\"ts\":" );
            Helper::writeJsonNumber( &body, event.moment.timestamp );
            body.push_back( ',' );
            body.append( json.substr( 1 ) );

            event.sent = true;

            ++count;
        }

        body.append( "]}" );

        m_sentCount = count;
        m_changed = true;

        _request->url = m_desc.url;

        Detail::addHeader( _request, HEADER_CONTENT_TYPE, HEADER_CONTENT_TYPE_JSON );

        if( clock == ECT_DEVICE )
        {
            // What this device takes for the present moment, by the same
            // clock the events are stamped with.
            Timestamp sentTimestamp = this->getTimestamp_( ECT_DEVICE, _monotonic );

            String sentAt;
            Helper::writeJsonNumber( &sentAt, sentTimestamp );

            Detail::addHeader( _request, HEADER_SENT_AT, sentAt );
        }

        if( m_desc.registerUrl.empty() == true )
        {
            Detail::addAuthorization( _request, m_desc.token );

            return;
        }

        if( m_buildTokenFallback == true )
        {
            Detail::addAuthorization( _request, m_desc.token );

            return;
        }

        // Events go under the install's own token once there is one.
        Detail::addAuthorization( _request, m_installToken );
    }
    //////////////////////////////////////////////////////////////////////////
    bool ClientCore::completeRegistration_( const ResponseDesc & _response, Timestamp _monotonic )
    {
        m_registering = false;

        if( Detail::isServerWithoutInstallTokens( _response ) == true )
        {
            // The build token is what this server expects, exactly as
            // without registerUrl.
            m_buildTokenFallback = true;
            m_installTokenUsable = true;
            m_installTokenFresh = true;

            m_nextAttempt = 0;

            return true;
        }

        if( Detail::isInstallTaken( _response ) == true )
        {
            // The host's id belongs to another copy of the game, and this
            // one cannot prove otherwise: the state was lost, or the id was
            // copied with a backup. It takes an id of its own and keeps it.
            bool first = m_installId.empty();

            this->replaceInstallId_();

            if( first == true )
            {
                m_nextAttempt = 0;

                return true;
            }

            this->scheduleRetry_( _response, _monotonic );

            return false;
        }

        // A host that does not hand over the body cannot deliver a token.
        // That counts as a failure: events never go unsigned.
        String installToken;
        if( Detail::readInstallToken( _response, &installToken ) == false )
        {
            this->scheduleRetry_( _response, _monotonic );

            return false;
        }

        m_installToken.swap( installToken );
        m_installTokenUsable = true;
        m_installTokenFresh = true;
        m_buildTokenFallback = false;

        m_changed = true;

        ++m_statistics.registered;

        // The growing pause between failures is kept as it is: only a batch
        // the server took proves that things work again.
        m_nextAttempt = 0;

        return true;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::replaceInstallId_()
    {
        uint64_t idHigh = m_randomizer.getRandom();
        uint64_t idLow = m_randomizer.getRandom();

        m_installId.clear();
        Detail::writeUniqueId( &m_installId, idHigh, idLow );

        // The token was not good enough to prove the old id, and it says
        // nothing about the new one.
        m_installToken.clear();

        m_changed = true;
    }
    //////////////////////////////////////////////////////////////////////////
    bool ClientCore::completeBatch_( const ResponseDesc & _response, Timestamp _monotonic )
    {
        size_t count = m_sentCount;

        m_sentCount = 0;

        if( Detail::isBatchAccepted( _response, count ) == true )
        {
            this->removeSentEvents_( count, _monotonic );

            this->countAcceptedEvents_( count, _response );

            return false;
        }

        if( Detail::isPermanentRefusal( _response ) == true )
        {
            this->removeSentEvents_( count, _monotonic );

            m_statistics.refused += count;

            return false;
        }

        if( this->isInstallTokenRejected_( _response.status ) == true )
        {
            // The server no longer knows this token. The events stay in the
            // queue, and the next attempt registers first.
            m_installTokenUsable = false;

            if( m_installTokenFresh == false )
            {
                // It worked before, so it has simply expired: no pause.
                ++m_statistics.retries;

                m_nextAttempt = 0;

                return true;
            }

            // Refused straight after it was issued: something is wrong on
            // the server's side, so wait like after any other failure.
            m_installTokenFresh = false;
        }

        this->scheduleRetry_( _response, _monotonic );

        return false;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::countAcceptedEvents_( size_t _count, const ResponseDesc & _response )
    {
        // The server keeps what the tracking plan describes and says how much
        // of the batch was something else.
        uint64_t rejected = 0;
        if( Helper::readJsonNumber( _response.body, ANSWER_REJECTED, &rejected ) == false )
        {
            rejected = 0;
        }

        if( rejected > _count )
        {
            rejected = _count;
        }

        uint64_t trimmed = 0;
        if( Helper::readJsonNumber( _response.body, ANSWER_TRIMMED, &trimmed ) == false )
        {
            trimmed = 0;
        }

        m_statistics.delivered += _count - rejected;
        m_statistics.refused += rejected;
        m_statistics.trimmed += trimmed;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::removeSentEvents_( size_t _count, Timestamp _monotonic )
    {
        DequeEvents::difference_type count = static_cast<DequeEvents::difference_type>(_count);
        DequeEvents::iterator begin = m_queue.begin();
        DequeEvents::iterator end = begin + count;

        m_queue.erase( begin, end );

        m_changed = true;

        // Either answer means the server knew who was sending.
        m_installTokenFresh = false;

        m_backoff = 0;
        m_nextAttempt = 0;
        m_waitingSince = _monotonic;

        if( m_queue.empty() == false )
        {
            return;
        }

        m_flushRequested = false;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::scheduleRetry_( const ResponseDesc & _response, Timestamp _monotonic )
    {
        ++m_statistics.retries;

        uint64_t retryMax = m_desc.retryMaxMilliseconds;

        // Each pause is twice the previous one, within the bounds of the desc.
        uint64_t backoff = m_backoff == 0 ? m_desc.retryMinMilliseconds : m_backoff * RETRY_BACKOFF_FACTOR;

        if( backoff > retryMax )
        {
            backoff = retryMax;
        }

        m_backoff = backoff;

        uint64_t pause = backoff;

        if( m_desc.retryJitter == true )
        {
            // From half to full: devices that failed together do not return
            // together.
            uint64_t half = pause / 2;
            uint64_t spread = m_randomizer.getRandomBelow( half + 1 );

            pause = pause - half + spread;
        }

        uint64_t retryAfter = Detail::getRetryAfter( _response );

        if( retryAfter > retryMax )
        {
            retryAfter = retryMax;
        }

        if( retryAfter > pause )
        {
            pause = retryAfter;
        }

        m_nextAttempt = _monotonic + pause;
    }
    //////////////////////////////////////////////////////////////////////////
    void ClientCore::trimQueue_()
    {
        DequeEvents::difference_type sentCount = static_cast<DequeEvents::difference_type>(m_sentCount);

        // The events of the request in the air are never dropped: the answer
        // to it counts them.
        while( m_queue.size() - m_sentCount > m_desc.maxQueueEvents )
        {
            DequeEvents::iterator oldest = m_queue.begin() + sentCount;

            m_queue.erase( oldest );

            ++m_statistics.overflowed;
        }
    }
    //////////////////////////////////////////////////////////////////////////
}

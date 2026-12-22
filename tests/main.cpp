#include "TestCheck.h"
#include "TestHost.h"

#include "Playmetry/Playmetry.h"

#include "JsonHelper.h"

#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    const Char * const TEST_INGEST_URL = "http://host/v1/ingest";
    const Char * const TEST_REGISTER_URL = "http://host/v1/register";
    const Char * const TEST_BUILD_TOKEN = "build-token";
    const uint64_t TEST_DAY_MILLISECONDS = 86400000;
    //////////////////////////////////////////////////////////////////////////
    namespace Detail
    {
        //////////////////////////////////////////////////////////////////////////
        static ClientDesc makeDesc()
        {
            ClientDesc desc;
            desc.url = TEST_INGEST_URL;
            desc.project = "game";
            desc.installId = "install-1";
            desc.sessionId = "session-1";
            desc.appVersion = "1.2.3";
            desc.plan = "0123456789abcdef";
            desc.retryJitter = false;

            return desc;
        }
        //////////////////////////////////////////////////////////////////////////
        static ClientDesc makeRegistrationDesc()
        {
            ClientDesc desc = Detail::makeDesc();
            desc.registerUrl = TEST_REGISTER_URL;
            desc.token = TEST_BUILD_TOKEN;

            return desc;
        }
        //////////////////////////////////////////////////////////////////////////
        static size_t countText( const String & _text, const String & _part )
        {
            size_t count = 0;

            for( size_t position = _text.find( _part ); position != String::npos; position = _text.find( _part, position + _part.size() ) )
            {
                ++count;
            }

            return count;
        }
        //////////////////////////////////////////////////////////////////////////
        static bool hasText( const String & _text, const String & _part )
        {
            if( _text.find( _part ) == String::npos )
            {
                return false;
            }

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        static String getHeader( const RequestDesc & _request, const String & _name )
        {
            for( const HeaderDesc & header : _request.headers )
            {
                if( header.name == _name )
                {
                    return header.value;
                }
            }

            return String();
        }
        //////////////////////////////////////////////////////////////////////////
        static bool isRegistration( const RequestDesc & _request )
        {
            if( _request.url != TEST_REGISTER_URL )
            {
                return false;
            }

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        static StatisticsDesc getStatistics( const Client & _client )
        {
            StatisticsDesc statistics;
            _client.getStatistics( &statistics );

            return statistics;
        }
        //////////////////////////////////////////////////////////////////////////
        static String saveState( Client & _client )
        {
            String state;
            _client.save( &state );

            return state;
        }
        //////////////////////////////////////////////////////////////////////////
        static void answerToken( ResponseDesc * const _response, const String & _token )
        {
            _response->status = 200;
            _response->body = "{\"token\":\"" + _token + "\",\"expires_at\":1800000600000}";
        }
        //////////////////////////////////////////////////////////////////////////
        static void testBatching()
        {
            TestHost host;
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            client.track( "level_start", {{"level", 3}, {"mode", "hard"}, {"first", true}, {"ratio", 0.5}} );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 0 ); // one event waits for company

            host.advanceTime( 29999 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 0 );

            host.advanceTime( 1 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 ); // the oldest waited for the whole interval

            RequestDesc request = host.getRequest( 0 );
            PLAYMETRY_TEST_CHECK( request.url == TEST_INGEST_URL );
            PLAYMETRY_TEST_CHECK( Detail::getHeader( request, "Content-Type" ) == "application/json" );
            PLAYMETRY_TEST_CHECK( Detail::getHeader( request, "X-Playmetry-Sent-At" ) == std::to_string( host.getTimestamp() ) );
            PLAYMETRY_TEST_CHECK( Detail::getHeader( request, "Authorization" ).empty() == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( request.body, "{\"sdk\":\"" PLAYMETRY_SDK_NAME "\",\"project\":\"game\",\"environment\":\"prod\"" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( request.body, "\"plan\":\"0123456789abcdef\"" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( request.body, "\"name\":\"level_start\"" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( request.body, "\"ts\":1800000000000" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( request.body, "\"seq\":1" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( request.body, "\"session_id\":\"session-1\"" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( request.body, "\"params\":{\"level\":3,\"mode\":\"hard\",\"first\":true,\"ratio\":0.5}}]}" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( request.body, "user_id" ) == false ); // empty fields are not sent

            StatisticsDesc statistics = Detail::getStatistics( client );
            PLAYMETRY_TEST_CHECK( statistics.tracked == 1 );
            PLAYMETRY_TEST_CHECK( statistics.delivered == 1 );
            PLAYMETRY_TEST_CHECK( statistics.queued == 0 );
            PLAYMETRY_TEST_CHECK( statistics.lastStatus == 200 );

            for( uint32_t index = 0; index != 40; ++index )
            {
                client.track( "tap" );
            }

            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 ); // a full batch does not wait
            PLAYMETRY_TEST_CHECK( Detail::countText( host.getRequest( 1 ).body, "\"name\":\"tap\"" ) == 40 );

            client.track( "purchase" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 3 ); // a flush does not wait either

            // A flush with nothing to send is not remembered for later events.
            client.flush();
            client.track( "after" );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 3 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testIdsAndEscaping()
        {
            TestHost host;
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            String odd = "quote\" slash\\ line\n tab\t bell\x07 кириллица";
            client.track( "note", {{"text", odd}, {"nan", std::nan( "" )}, {"big", uint64_t( 18446744073709551615ULL )}, {"neg", int64_t( -9007199254740993LL )}} );
            client.track( "note", {}, 1700000000123ULL );
            client.flush();

            String body = host.getRequest( 0 ).body;
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "quote\\\" slash\\\\ line\\n tab\\t bell\\u0007 кириллица" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"nan\":null" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"big\":18446744073709551615" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"neg\":-9007199254740993" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"ts\":1700000000123" ) == true ); // the caller's moment wins
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"params\":{}}" ) == true );

            std::set<String> ids;

            String idKey = "\"id\":\"";

            for( size_t position = body.find( idKey ); position != String::npos; position = body.find( idKey, position + 1 ) )
            {
                String id = body.substr( position + idKey.size(), 36 );

                PLAYMETRY_TEST_CHECK( id.size() == 36 );
                PLAYMETRY_TEST_CHECK( id[8] == '-' && id[13] == '-' && id[18] == '-' && id[23] == '-' );
                PLAYMETRY_TEST_CHECK( id[14] == '4' );
                PLAYMETRY_TEST_CHECK( id[19] == '8' || id[19] == '9' || id[19] == 'a' || id[19] == 'b' );
                PLAYMETRY_TEST_CHECK( id.find_first_not_of( "0123456789abcdef-" ) == String::npos );

                ids.insert( id );
            }

            PLAYMETRY_TEST_CHECK( ids.size() == 2 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testValues()
        {
            TestHost host;
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            short narrow = -3;
            unsigned short narrowUnsigned = 3;
            long wide = -4L;
            unsigned long wideUnsigned = 4UL;
            long long widest = -5LL;
            unsigned long long widestUnsigned = 5ULL;
            size_t size = 6;
            float single = 1.5f;
            const Char * absent = nullptr;
            StringView view = "view";

            // Every built-in number type finds its overload without a cast.
            client.track( "values", {
                {"narrow", narrow}, {"narrow_unsigned", narrowUnsigned},
                {"plain", -2}, {"plain_unsigned", 2U},
                {"wide", wide}, {"wide_unsigned", wideUnsigned},
                {"widest", widest}, {"widest_unsigned", widestUnsigned},
                {"size", size}, {"single", single}, {"real", 1e21},
                {"absent", absent}, {"view", view}, {"none", Value()}
            } );
            client.flush();

            String body = host.getRequest( 0 ).body;
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"narrow\":-3,\"narrow_unsigned\":3,\"plain\":-2,\"plain_unsigned\":2" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"wide\":-4,\"wide_unsigned\":4,\"widest\":-5,\"widest_unsigned\":5" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"size\":6,\"single\":1.5,\"real\":1e+21" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"absent\":\"\",\"view\":\"view\",\"none\":null" ) == true );

            Value text( "text" );
            PLAYMETRY_TEST_CHECK( text.getType() == EVT_TEXT );
            PLAYMETRY_TEST_CHECK( text.getText() == "text" );

            Value flag( true );
            PLAYMETRY_TEST_CHECK( flag.getType() == EVT_BOOLEAN );
            PLAYMETRY_TEST_CHECK( flag.getBoolean() == true );

            Value integer( -7 );
            PLAYMETRY_TEST_CHECK( integer.getType() == EVT_INTEGER );
            PLAYMETRY_TEST_CHECK( integer.getInteger() == -7 );

            Value natural( 7U );
            PLAYMETRY_TEST_CHECK( natural.getType() == EVT_UNSIGNED );
            PLAYMETRY_TEST_CHECK( natural.getUnsigned() == 7 );

            Value real( 0.25 );
            PLAYMETRY_TEST_CHECK( real.getType() == EVT_REAL );
            PLAYMETRY_TEST_CHECK( real.getReal() == 0.25 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testRealUnderLocale()
        {
            // A game or a library it links may switch the C locale, and with
            // it the decimal separator printf uses.
            const Char * current = std::setlocale( LC_NUMERIC, nullptr );
            String previous = current == nullptr ? "C" : current;

            double half = 0.5;
            double small = -1.25e-7;

            String expectedHalf;
            Helper::writeJsonReal( &expectedHalf, half );

            String expectedSmall;
            Helper::writeJsonReal( &expectedSmall, small );

            PLAYMETRY_TEST_CHECK( expectedHalf == "0.5" );
            PLAYMETRY_TEST_CHECK( expectedSmall.find( "e-07" ) != String::npos );

            const Char * candidates[] = {"de_DE.UTF-8", "ru_RU.UTF-8", "fr_FR.UTF-8", "de_DE", "German_Germany.1252"};

            bool switched = false;

            for( const Char * candidate : candidates )
            {
                if( std::setlocale( LC_NUMERIC, candidate ) == nullptr )
                {
                    continue;
                }

                Char probe[16];
                std::snprintf( probe, sizeof( probe ), "%.1f", half );

                if( String( probe ) == "0.5" )
                {
                    continue;
                }

                switched = true;

                break;
            }

            if( switched == false )
            {
                std::setlocale( LC_NUMERIC, previous.c_str() );

                std::printf( "playmetry: no locale with another decimal separator here, that check is skipped\n" );

                return;
            }

            String localeHalf;
            Helper::writeJsonReal( &localeHalf, half );

            String localeSmall;
            Helper::writeJsonReal( &localeSmall, small );

            std::setlocale( LC_NUMERIC, previous.c_str() );

            PLAYMETRY_TEST_CHECK( localeHalf == expectedHalf );
            PLAYMETRY_TEST_CHECK( localeSmall == expectedSmall );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testJson()
        {
            String text;
            PLAYMETRY_TEST_CHECK( Helper::readJsonText( "{\"token\":\"abc\",\"expires_at\":1}", "token", &text ) == true );
            PLAYMETRY_TEST_CHECK( text == "abc" );

            PLAYMETRY_TEST_CHECK( Helper::readJsonText( "{ \"expires_at\" : 1,\n\t\"token\" :\r\n \"spaced\" }", "token", &text ) == true );
            PLAYMETRY_TEST_CHECK( text == "spaced" );

            // The name also stands as a value in front of the real field.
            PLAYMETRY_TEST_CHECK( Helper::readJsonText( "{\"kind\":\"token\",\"token\":\"real\"}", "token", &text ) == true );
            PLAYMETRY_TEST_CHECK( text == "real" );

            PLAYMETRY_TEST_CHECK( Helper::readJsonText( "{\"token\":12}", "token", &text ) == false );
            PLAYMETRY_TEST_CHECK( Helper::readJsonText( "{\"token\":\"unfinished", "token", &text ) == false );
            PLAYMETRY_TEST_CHECK( Helper::readJsonText( "{\"token\"", "token", &text ) == false );
            PLAYMETRY_TEST_CHECK( Helper::readJsonText( "{\"other\":\"x\"}", "token", &text ) == false );
            PLAYMETRY_TEST_CHECK( Helper::readJsonText( "", "token", &text ) == false );

            uint64_t number = 0;
            PLAYMETRY_TEST_CHECK( Helper::readJsonNumber( "{\"accepted\":3,\"server_ms\": 1800000000123}", "server_ms", &number ) == true );
            PLAYMETRY_TEST_CHECK( number == 1800000000123ULL );
            PLAYMETRY_TEST_CHECK( Helper::readJsonNumber( "{\"server_ms\":18000", "server_ms", &number ) == false ); // an answer cut short
            PLAYMETRY_TEST_CHECK( Helper::readJsonNumber( "{\"server_ms\":\"5\"}", "server_ms", &number ) == false );
            PLAYMETRY_TEST_CHECK( Helper::readJsonNumber( "{\"server_ms\":-5}", "server_ms", &number ) == false );
            PLAYMETRY_TEST_CHECK( Helper::readJsonNumber( "{\"server_ms\":99999999999999999999}", "server_ms", &number ) == false );
            PLAYMETRY_TEST_CHECK( number == 1800000000123ULL );

            bool flag = false;
            PLAYMETRY_TEST_CHECK( Helper::readJsonBoolean( "{\"error\":\"x\", \"permanent\" : true}", "permanent", &flag ) == true );
            PLAYMETRY_TEST_CHECK( flag == true );
            PLAYMETRY_TEST_CHECK( Helper::readJsonBoolean( "{\"permanent\":false}", "permanent", &flag ) == true );
            PLAYMETRY_TEST_CHECK( flag == false );
            PLAYMETRY_TEST_CHECK( Helper::readJsonBoolean( "{\"permanent\":1}", "permanent", &flag ) == false );
            // The same words inside a text of the server do not count.
            PLAYMETRY_TEST_CHECK( Helper::readJsonBoolean( "{\"error\":\"bad \\\"permanent\\\":true\"}", "permanent", &flag ) == false );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testIdentity()
        {
            TestHost host;
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            client.track( "before" );
            client.setSessionId( "session-2" );
            client.setUserId( "user-7" );
            client.track( "after" );
            client.flush();

            String body = host.getRequest( 0 ).body;
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"name\":\"before\",\"seq\":1,\"session_id\":\"session-1\",\"params\"" ) == true ); // an event keeps the session and the player it was tracked with
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"name\":\"after\",\"seq\":2,\"session_id\":\"session-2\",\"user_id\":\"user-7\",\"params\"" ) == true );

            String head = body.substr( 0, body.find( "\"events\":" ) );
            PLAYMETRY_TEST_CHECK( Detail::hasText( head, "\"install_id\":\"install-1\"" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( head, "user_id" ) == false ); // the player belongs to the event, not to the batch
        }
        //////////////////////////////////////////////////////////////////////////
        static void testRetry()
        {
            TestHost host;
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            client.track( "a" );
            host.setAnswer( 503 );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 1 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).retries == 1 );

            client.track( "b" );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 ); // waiting out the pause

            host.advanceTime( 1999 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 );

            host.advanceTime( 1 );
            host.setAnswer( 0 ); // no answer at all
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 );

            String firstBody = host.getRequest( 0 ).body;
            String secondBody = host.getRequest( 1 ).body;
            PLAYMETRY_TEST_CHECK( Detail::countText( secondBody, "\"name\":" ) == 2 ); // the same event goes again, with what came since

            String firstId = firstBody.substr( firstBody.find( "\"id\":\"" ), 44 );
            PLAYMETRY_TEST_CHECK( Detail::hasText( secondBody, firstId ) == true ); // under the same id

            host.advanceTime( 3999 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 ); // the pause doubled

            host.advanceTime( 1 );
            host.setAnswer( 429, 60000 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 3 );

            host.advanceTime( 59999 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 3 ); // the server's Retry-After is longer than ours

            host.advanceTime( 1 );
            host.setAnswer( 200 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 4 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 0 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).delivered == 2 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).retries == 3 );

            // The pause starts over after a success.
            client.track( "c" );
            host.setAnswer( 500 );
            client.flush();
            host.advanceTime( 2000 );
            host.setAnswer( 200 );
            client.tick();
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).delivered == 3 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testRetryBounds()
        {
            TestHost host;
            ClientDesc desc = Detail::makeDesc();
            desc.retryMinMilliseconds = 1000;
            desc.retryMaxMilliseconds = 3000;
            Client client( desc, host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            client.track( "a" );
            host.setAnswer( 503 );
            client.flush(); // pause 1000
            host.advanceTime( 1000 );
            client.tick(); // pause 2000
            host.advanceTime( 2000 );
            client.tick(); // pause 3000, not 4000
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 3 );

            host.advanceTime( 2999 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 3 );

            // A Retry-After longer than the longest pause is cut to it.
            host.advanceTime( 1 );
            host.setAnswer( 429, 3600000 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 4 );

            host.advanceTime( 2999 );
            host.setAnswer( 200 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 4 ); // cut, but not ignored

            host.advanceTime( 1 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 5 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).delivered == 1 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testRetryJitter()
        {
            TestHost host;
            ClientDesc desc = Detail::makeDesc();
            desc.retryJitter = true;
            Client client( desc, host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            client.track( "a" );
            host.setAnswer( 503 );
            client.flush();

            // The pause is somewhere from half of 2000 to all of it.
            host.advanceTime( 999 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 );

            host.advanceTime( 1001 );
            host.setAnswer( 200 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testRefusal()
        {
            TestHost host;
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            client.track( "a" );
            host.setAnswer( 400, "{\"error\":\"unreadable\",\"permanent\":true}" );
            client.flush();
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 0 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).refused == 1 ); // the same bytes can never succeed

            // Only the server's own word ends an event. A status alone may
            // come from anything on the way.
            int32_t statuses[] = {400, 401, 403, 404, 408, 409, 413, 422, 425, 429, 500, 503, 0, 302};

            for( int32_t status : statuses )
            {
                TestHost other;
                Client keeper( Detail::makeDesc(), other.makeSend(), other.makeSystemClock(), other.makeMonotonicClock() );

                keeper.track( "b" );
                other.setAnswer( status, "<html>nginx</html>" );
                keeper.flush();
                PLAYMETRY_TEST_CHECK( Detail::getStatistics( keeper ).queued == 1 );
                PLAYMETRY_TEST_CHECK( Detail::getStatistics( keeper ).refused == 0 );
                PLAYMETRY_TEST_CHECK( Detail::getStatistics( keeper ).lastStatus == status );
            }
        }
        //////////////////////////////////////////////////////////////////////////
        static void testCaptivePortal()
        {
            // The hotel's Wi-Fi answers 200 to everything with a page of its own.
            TestHost host;
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            client.track( "a" );
            host.setAnswer( 200, "<html>Welcome! Accept the terms</html>" );
            client.flush();
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 1 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).delivered == 0 );

            host.advanceTime( 2000 );
            host.setAnswer( 200, "{\"accepted\":1,\"rejected\":0,\"trimmed\":0}" );
            client.tick();
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 0 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).delivered == 1 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testServerVerdict()
        {
            // The server takes only what the plan describes and says how much
            // of the batch was something else.
            TestHost host;
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            client.track( "good" );
            client.track( "cut" );
            client.track( "unknown" );
            host.setAnswer( 200, "{\"accepted\":2,\"rejected\":1,\"trimmed\":1}" );
            client.flush();

            StatisticsDesc statistics = Detail::getStatistics( client );
            PLAYMETRY_TEST_CHECK( statistics.queued == 0 ); // a refused event is not sent again
            PLAYMETRY_TEST_CHECK( statistics.delivered == 2 );
            PLAYMETRY_TEST_CHECK( statistics.refused == 1 );
            PLAYMETRY_TEST_CHECK( statistics.trimmed == 1 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testSilentHost()
        {
            // The engine lost the request and never answers.
            TestHost host;
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            host.setHold( true );
            client.track( "a" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 );

            host.advanceTime( 89999 );
            client.tick();
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).retries == 0 ); // still hoping

            host.advanceTime( 1 );
            client.tick();
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).retries == 1 );
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 ); // a failure like any other, with a pause

            host.advanceTime( 2000 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 );

            // Both answers come now. The first belongs to nothing any more.
            host.release( 400, "{\"permanent\":true}" );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).refused == 1 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 0 );

            // An answer that comes late on its own changes nothing.
            client.track( "b" );
            client.flush();
            host.advanceTime( 90000 );
            client.tick();
            host.release( 200 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).delivered == 0 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 1 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testRequestInTheAirAndOverflow()
        {
            TestHost host;
            ClientDesc desc = Detail::makeDesc();
            desc.maxQueueEvents = 5;
            Client client( desc, host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            host.setHold( true );
            client.track( "first" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 );

            for( int32_t index = 0; index != 8; ++index )
            {
                client.track( "later", {{"i", index}} );
            }

            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 ); // one request at a time
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 6 ); // the event in the air is never dropped
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).overflowed == 3 );

            host.setHold( false );
            host.release( 200 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 5 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).delivered == 1 );

            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 ); // the flush asked for during the request is remembered

            String body = host.getRequest( 1 ).body;
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"i\":3" ) == true ); // the oldest three were dropped
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"i\":2" ) == false );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testAnswerAfterClient()
        {
            TestHost host;
            host.setHold( true );

            {
                Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
                client.track( "last" );
                client.flush();
            }

            // The engine's HTTP thread answers when the client is long gone.
            host.release( 200 );
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testBatchLimits()
        {
            TestHost host;
            ClientDesc desc = Detail::makeDesc();
            desc.maxBatchEvents = 3;
            Client client( desc, host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            for( uint32_t index = 0; index != 7; ++index )
            {
                client.track( "e" );
            }

            client.flush();
            client.tick();
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 3 );
            PLAYMETRY_TEST_CHECK( Detail::countText( host.getRequest( 0 ).body, "\"name\":" ) == 3 );
            PLAYMETRY_TEST_CHECK( Detail::countText( host.getRequest( 2 ).body, "\"name\":" ) == 1 );

            TestHost small;
            ClientDesc tightDesc = Detail::makeDesc();
            tightDesc.maxBatchBytes = 600;
            Client tight( tightDesc, small.makeSend(), small.makeSystemClock(), small.makeMonotonicClock() );

            tight.track( "big", {{"text", String( 2000, 'x' )}} );
            tight.track( "next" );
            tight.flush();
            PLAYMETRY_TEST_CHECK( small.getRequestCount() == 1 );
            PLAYMETRY_TEST_CHECK( Detail::countText( small.getRequest( 0 ).body, "\"name\":" ) == 1 ); // an oversized event still goes, alone

            tight.tick();
            PLAYMETRY_TEST_CHECK( small.getRequestCount() == 2 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( tight ).delivered == 2 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testDateChanged()
        {
            // Players move the date to refill timers, and then move it back.
            // The client counts by itself and does not notice.
            TestHost host;
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            int64_t day = static_cast<int64_t>(TEST_DAY_MILLISECONDS);

            client.track( "before" );
            host.changeDate( -day );
            host.advanceTime( 1000 );
            client.track( "after" );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 0 ); // the change is no reason to send early

            host.advanceTime( 29000 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 ); // nor late

            RequestDesc request = host.getRequest( 0 );
            PLAYMETRY_TEST_CHECK( Detail::hasText( request.body, "\"ts\":1800000000000" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( request.body, "\"ts\":1800000001000" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::getHeader( request, "X-Playmetry-Sent-At" ) == "1800000030000" );

            host.setAnswer( 503 );
            client.track( "paused" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 );

            host.changeDate( 2 * day );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 ); // a pause is a pause

            host.advanceTime( 2000 );
            host.setAnswer( 200 );
            client.tick();
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 0 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testServerClock()
        {
            // The device lives in 2027 and the server three hours earlier.
            TestHost host;
            Timestamp serverStart = host.getTimestamp() - 10800000;
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            client.track( "first" );
            host.setServerTimestamp( serverStart );
            host.setHold( true );
            client.flush();

            RequestDesc device = host.getRequest( 0 );
            PLAYMETRY_TEST_CHECK( Detail::hasText( device.body, "\"clock\":\"device\"" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::getHeader( device, "X-Playmetry-Sent-At" ) == "1800000000000" );

            // Tracked while the first answer is on its way, so still by the
            // device's date.
            host.advanceTime( 400 );
            client.track( "second" );

            // The server fails, but the time in its answer is good. The first
            // event is known to it by its stamp and must not change; the
            // second has never left and moves to the server's time.
            host.release( 503, "{\"error\":\"busy\",\"server_ms\":" + std::to_string( serverStart + 200 ) + "}" );
            host.setHold( false );
            client.track( "third" );
            host.advanceTime( 2000 );
            client.tick();
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 3 );

            RequestDesc repeated = host.getRequest( 1 );
            PLAYMETRY_TEST_CHECK( repeated.body == device.body );
            PLAYMETRY_TEST_CHECK( Detail::getHeader( repeated, "X-Playmetry-Sent-At" ) == "1800000002400" );

            RequestDesc server = host.getRequest( 2 );
            PLAYMETRY_TEST_CHECK( Detail::hasText( server.body, "\"clock\":\"server\"" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::getHeader( server, "X-Playmetry-Sent-At" ).empty() == true );
            PLAYMETRY_TEST_CHECK( Detail::countText( server.body, "\"ts\":" + std::to_string( serverStart + 400 ) ) == 2 ); // both, exactly by the server
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 0 );

            // The date of the device no longer matters at all.
            host.changeDate( 86400000LL * 365 );
            client.track( "fourth" );
            client.flush();
            PLAYMETRY_TEST_CHECK( Detail::hasText( host.getRequest( 3 ).body, "\"ts\":" + std::to_string( host.getServerTimestamp() ) ) == true );

            // The counter stood still for an hour. The next answer shows it.
            host.setServerTimestamp( host.getServerTimestamp() + 3600000 );
            client.track( "fifth" );
            client.flush();
            client.track( "sixth" );
            client.flush();
            PLAYMETRY_TEST_CHECK( Detail::hasText( host.getRequest( 5 ).body, "\"ts\":" + std::to_string( host.getServerTimestamp() ) ) == true );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testSlowAnswer()
        {
            // A good clock is not spoiled by one answer that took a minute.
            TestHost host;
            Timestamp serverStart = 1700000000000ULL;
            host.setServerTimestamp( serverStart );
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            client.track( "sync" );
            client.flush();

            host.setHold( true );
            client.track( "slow" );
            client.flush();
            host.advanceTime( 60000 );
            host.release( 200, "{\"accepted\":1,\"server_ms\":" + std::to_string( serverStart + 100 ) + "}" );
            host.setHold( false );

            client.track( "next" );
            client.flush();
            PLAYMETRY_TEST_CHECK( Detail::hasText( host.getRequest( 2 ).body, "\"ts\":" + std::to_string( serverStart + 60000 ) ) == true );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testHostTimestamp()
        {
            // The engine queued an event five minutes ago and names the date
            // of the device. Only the five minutes are believed.
            TestHost host;
            Timestamp serverStart = 1700000000000ULL;
            host.setServerTimestamp( serverStart );
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            client.track( "sync" );
            client.flush();
            client.track( "earlier", {}, host.getTimestamp() - 300000 );
            client.track( "from_the_future", {}, host.getTimestamp() + 300000 );
            client.flush();

            String body = host.getRequest( 1 ).body;
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"ts\":" + std::to_string( serverStart - 300000 ) ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"ts\":" + std::to_string( serverStart ) + "," ) == true );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testClockOverLaunches()
        {
            // Offline launch by a wrong date, then a launch with a network.
            TestHost host;
            String state;

            {
                Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
                client.track( "offline" );
                client.save( &state );
            }

            host.advanceTime( TEST_DAY_MILLISECONDS );
            host.setServerTimestamp( 1700000000000ULL );

            host.setScript( []( const RequestDesc & _request, ResponseDesc * const _response )
            {
                if( Detail::isRegistration( _request ) == true )
                {
                    Detail::answerToken( _response, "pmi1.any.signature" );

                    return;
                }

                _response->status = 200;
                _response->body = "{\"accepted\":1}";
            } );

            // The registration already brings the time, so not one event goes
            // by the date of the device.
            Client client( Detail::makeRegistrationDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
            PLAYMETRY_TEST_CHECK( client.restore( state ) == true );
            client.track( "online" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 );

            String body = host.getRequest( 1 ).body;
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"clock\":\"server\"" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"ts\":" + std::to_string( 1700000000000ULL - TEST_DAY_MILLISECONDS ) ) == true ); // a day ago
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"ts\":1700000000000" ) == true );

            // The state may also come back after the first answer.
            Client late( Detail::makeRegistrationDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
            late.track( "online" );
            late.flush();
            PLAYMETRY_TEST_CHECK( late.restore( state ) == true );
            late.flush();

            String lateBody = host.getRequest( host.getRequestCount() - 1 ).body;
            PLAYMETRY_TEST_CHECK( Detail::hasText( lateBody, "\"name\":\"offline\"" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( lateBody, "\"ts\":" + std::to_string( 1700000000000ULL - TEST_DAY_MILLISECONDS ) ) == true );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testSentEventOverLaunches()
        {
            // The request left, the answer did not come, the game was closed.
            // The server may have the event already, so the next launch sends
            // it under the same stamp although it knows better by then.
            TestHost host;
            String state;

            {
                Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
                host.setAnswer( 0 );
                client.track( "maybe" );
                client.flush();
                client.save( &state );
            }

            String sent = host.getRequest( 0 ).body;
            String stamped = sent.substr( sent.find( "{\"ts\":" ) );

            host.clearRequests();
            host.setAnswer( 200 );
            host.setServerTimestamp( 1700000000000ULL );
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
            client.track( "sync" );
            client.flush();
            PLAYMETRY_TEST_CHECK( client.restore( state ) == true );
            client.flush();

            RequestDesc repeated = host.getRequest( 1 );
            PLAYMETRY_TEST_CHECK( Detail::hasText( repeated.body, stamped ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( repeated.body, "\"clock\":\"device\"" ) == true );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testUnsavedChanges()
        {
            TestHost host;
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
            PLAYMETRY_TEST_CHECK( client.hasUnsavedChanges() == false );

            client.track( "a" );
            PLAYMETRY_TEST_CHECK( client.hasUnsavedChanges() == true );

            Detail::saveState( client );
            PLAYMETRY_TEST_CHECK( client.hasUnsavedChanges() == false );

            client.tick();
            PLAYMETRY_TEST_CHECK( client.hasUnsavedChanges() == false ); // nothing was due

            host.setHold( true );
            client.flush();
            PLAYMETRY_TEST_CHECK( client.hasUnsavedChanges() == true ); // the event is in the air now
            Detail::saveState( client );

            host.release( 200 );
            PLAYMETRY_TEST_CHECK( client.hasUnsavedChanges() == true ); // and delivered
        }
        //////////////////////////////////////////////////////////////////////////
        static void testInstallTaken()
        {
            // The state was lost while the id stayed, or a backup put the id
            // on a second phone. The server does not give it to a stranger.
            TestHost host;
            String taken = "install-1";

            host.setScript( [&taken]( const RequestDesc & _request, ResponseDesc * const _response )
            {
                if( Detail::isRegistration( _request ) == false )
                {
                    _response->status = 200;

                    return;
                }

                if( taken.empty() == true || Detail::hasText( _request.body, "\"install_id\":\"" + taken + "\"" ) == true )
                {
                    _response->status = 409;
                    _response->body = "{\"error\":\"taken\",\"install_taken\":true}";

                    return;
                }

                Detail::answerToken( _response, "pmi1.own.signature" );
            } );

            String state;
            String ownId;

            {
                Client client( Detail::makeRegistrationDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
                client.track( "a" );
                client.flush();
                PLAYMETRY_TEST_CHECK( host.getRequestCount() == 3 ); // refused, registered under an own id, delivered

                client.getInstallId( &ownId );
                PLAYMETRY_TEST_CHECK( ownId.size() == 36 );
                PLAYMETRY_TEST_CHECK( Detail::hasText( host.getRequest( 1 ).body, "\"install_id\":\"" + ownId + "\"" ) == true );
                PLAYMETRY_TEST_CHECK( Detail::hasText( host.getRequest( 2 ).body, "\"install_id\":\"" + ownId + "\"" ) == true );
                PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).delivered == 1 );

                client.save( &state );
            }

            // The own id stays for the next launches...
            Client next( Detail::makeRegistrationDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
            PLAYMETRY_TEST_CHECK( next.restore( state ) == true );
            String nextId;
            next.getInstallId( &nextId );
            PLAYMETRY_TEST_CHECK( nextId == ownId );

            // ...until the host brings another one.
            ClientDesc changedDesc = Detail::makeRegistrationDesc();
            changedDesc.installId = "install 2";
            Client changed( changedDesc, host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
            PLAYMETRY_TEST_CHECK( changed.restore( state ) == true );
            String changedId;
            changed.getInstallId( &changedId );
            PLAYMETRY_TEST_CHECK( changedId == "install 2" );

            // A server that calls every id taken does not get a flood.
            taken.clear();
            host.clearRequests();
            Client stubborn( Detail::makeRegistrationDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
            stubborn.track( "a" );
            stubborn.flush();
            stubborn.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( stubborn ).queued == 1 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testSaveRestore()
        {
            TestHost host;
            String state;

            {
                Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
                host.setAnswer( 503 );
                client.track( "kept", {{"text", "line\nbreak"}} );
                client.track( "kept_too" );
                client.flush();
                client.save( &state );
            }

            PLAYMETRY_TEST_CHECK( Detail::countText( state, "\n" ) == 4 ); // the header, the counter and one line per event
            PLAYMETRY_TEST_CHECK( state.find( "playmetry-state 2\nseq 2\nevent device sent 1800000000000 {\"id\":\"" ) == 0 );

            TestHost next;
            ClientDesc desc = Detail::makeDesc();
            desc.sessionId = "session-2";
            Client client( desc, next.makeSend(), next.makeSystemClock(), next.makeMonotonicClock() );

            // Tracked before the state came back: it still goes after the older events.
            client.track( "early" );
            PLAYMETRY_TEST_CHECK( client.restore( state ) == true );
            client.track( "fresh" );
            client.flush();

            String body = next.getRequest( 0 ).body;
            PLAYMETRY_TEST_CHECK( Detail::countText( body, "\"name\":" ) == 4 );
            PLAYMETRY_TEST_CHECK( body.find( "\"name\":\"kept\"" ) < body.find( "\"name\":\"kept_too\"" ) );
            PLAYMETRY_TEST_CHECK( body.find( "\"name\":\"kept_too\"" ) < body.find( "\"name\":\"early\"" ) );
            PLAYMETRY_TEST_CHECK( body.find( "\"name\":\"early\"" ) < body.find( "\"name\":\"fresh\"" ) );
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"seq\":3,\"session_id\":\"session-2\"" ) == true ); // numbering continues
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"seq\":1,\"session_id\":\"session-1\"" ) == true ); // an old event keeps its session

            Client other( Detail::makeDesc(), next.makeSend(), next.makeSystemClock(), next.makeMonotonicClock() );
            PLAYMETRY_TEST_CHECK( other.restore( "" ) == false );
            PLAYMETRY_TEST_CHECK( other.restore( "something else\n" ) == false );
            PLAYMETRY_TEST_CHECK( other.restore( "playmetry-state 2\n" ) == false );
            PLAYMETRY_TEST_CHECK( other.restore( "playmetry-state 2\nsequence 3\n" ) == false );
            PLAYMETRY_TEST_CHECK( other.restore( "playmetry-state 2\nseq 1x\n" ) == false );
            PLAYMETRY_TEST_CHECK( other.restore( "playmetry-state 2\nseq 99999999999999999999999\n" ) == false );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( other ).queued == 0 );

            PLAYMETRY_TEST_CHECK( other.restore( "playmetry-state 2\nseq 12\nnot an event\nevent server new 5 {\"id\":\"x\"}\nevent server new x {\"id\":\"y\"}\nevent moon new 5 {\"id\":\"z\"}\nevent server old 5 {\"id\":\"z\"}\nevent server new 5 {}\nevent server\n" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( other ).queued == 1 );
            PLAYMETRY_TEST_CHECK( Detail::hasText( Detail::saveState( other ), "seq 12\n" ) == true );

            // The state of an older launch never moves the counter back.
            PLAYMETRY_TEST_CHECK( other.restore( "playmetry-state 2\nseq 5" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( Detail::saveState( other ), "seq 12\n" ) == true );

            // More than the queue holds: the oldest of the state are dropped.
            ClientDesc smallDesc = Detail::makeDesc();
            smallDesc.maxQueueEvents = 2;
            Client small( smallDesc, next.makeSend(), next.makeSystemClock(), next.makeMonotonicClock() );
            PLAYMETRY_TEST_CHECK( small.restore( "playmetry-state 2\nseq 3\nevent server new 1 {\"n\":1}\nevent server new 2 {\"n\":2}\nevent server new 3 {\"n\":3}\n" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( small ).queued == 2 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( small ).overflowed == 1 );
            PLAYMETRY_TEST_CHECK( Detail::hasText( Detail::saveState( small ), "{\"n\":1}" ) == false );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testInstallToken()
        {
            TestHost host;
            String issued = "pmi1.first.signature";

            host.setScript( [&issued]( const RequestDesc & _request, ResponseDesc * const _response )
            {
                if( Detail::isRegistration( _request ) == true )
                {
                    Detail::answerToken( _response, issued );

                    return;
                }

                _response->status = Detail::getHeader( _request, "Authorization" ) == "Bearer " + issued ? 200 : 401;
            } );

            String state;

            {
                Client client( Detail::makeRegistrationDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
                client.track( "first" );
                client.flush();

                // One flush registers and then sends what was due, without a tick between.
                PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 );

                RequestDesc registration = host.getRequest( 0 );
                PLAYMETRY_TEST_CHECK( Detail::isRegistration( registration ) == true );
                PLAYMETRY_TEST_CHECK( Detail::getHeader( registration, "Authorization" ) == "Bearer build-token" );
                PLAYMETRY_TEST_CHECK( Detail::getHeader( registration, "Content-Type" ) == "application/json" );
                PLAYMETRY_TEST_CHECK( registration.body == "{\"sdk\":\"" PLAYMETRY_SDK_NAME "\",\"project\":\"game\",\"install_id\":\"install-1\",\"app_version\":\"1.2.3\"}" ); // nothing to renew yet, and no events

                RequestDesc batch = host.getRequest( 1 );
                PLAYMETRY_TEST_CHECK( batch.url == TEST_INGEST_URL );
                PLAYMETRY_TEST_CHECK( Detail::getHeader( batch, "Authorization" ) == "Bearer pmi1.first.signature" );
                PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).registered == 1 );
                PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).delivered == 1 );

                client.track( "second" );
                client.flush();
                PLAYMETRY_TEST_CHECK( host.getRequestCount() == 3 ); // the token is reused
                PLAYMETRY_TEST_CHECK( Detail::isRegistration( host.getRequest( 2 ) ) == false );

                client.save( &state );
                PLAYMETRY_TEST_CHECK( Detail::hasText( state, "token pmi1.first.signature\n" ) == true );
            }

            // The next launch starts with the token of the last one.
            host.clearRequests();
            Client client( Detail::makeRegistrationDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
            PLAYMETRY_TEST_CHECK( client.restore( state ) == true );
            client.track( "third" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 );
            PLAYMETRY_TEST_CHECK( Detail::getHeader( host.getRequest( 0 ), "Authorization" ) == "Bearer pmi1.first.signature" );

            // The server stops taking the token: the client renews it, saying
            // which one it had, and delivers the same events without a pause.
            issued = "pmi1.second.signature";
            host.clearRequests();
            client.track( "fourth" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 3 );

            RequestDesc refused = host.getRequest( 0 );
            RequestDesc renewal = host.getRequest( 1 );
            RequestDesc repeated = host.getRequest( 2 );
            PLAYMETRY_TEST_CHECK( Detail::getHeader( refused, "Authorization" ) == "Bearer pmi1.first.signature" );
            PLAYMETRY_TEST_CHECK( Detail::isRegistration( renewal ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( renewal.body, "\"previous\":\"pmi1.first.signature\"" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::getHeader( repeated, "Authorization" ) == "Bearer pmi1.second.signature" );
            PLAYMETRY_TEST_CHECK( repeated.body == refused.body ); // the very same batch
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 0 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).delivered == 2 );
            PLAYMETRY_TEST_CHECK( Detail::hasText( Detail::saveState( client ), "token pmi1.second.signature\n" ) == true );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testInstallTokenRefusedAtOnce()
        {
            // A token refused straight after it was issued must not make the client spin.
            TestHost host;

            host.setScript( []( const RequestDesc & _request, ResponseDesc * const _response )
            {
                if( Detail::isRegistration( _request ) == true )
                {
                    Detail::answerToken( _response, "pmi1.any.signature" );

                    return;
                }

                _response->status = 401;
            } );

            Client client( Detail::makeRegistrationDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
            client.track( "kept" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 ); // registered, refused, and stopped
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 1 );

            host.advanceTime( 1999 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 );

            host.advanceTime( 1 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 4 ); // one more round after the pause
            PLAYMETRY_TEST_CHECK( Detail::isRegistration( host.getRequest( 2 ) ) == true );

            host.advanceTime( 3999 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 4 ); // and the pause doubled
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 1 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testRegistrationRefused()
        {
            // The server will not register now: events wait, nothing is sent unsigned.
            TestHost host;
            bool open = false;

            host.setScript( [&open]( const RequestDesc & _request, ResponseDesc * const _response )
            {
                if( Detail::isRegistration( _request ) == false )
                {
                    _response->status = 200;

                    return;
                }

                if( open == false )
                {
                    _response->status = 429;
                    _response->retryAfterMilliseconds = 60000;

                    return;
                }

                Detail::answerToken( _response, "pmi1.late.signature" );
            } );

            Client client( Detail::makeRegistrationDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
            client.track( "waiting" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 );
            PLAYMETRY_TEST_CHECK( Detail::isRegistration( host.getRequest( 0 ) ) == true );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 1 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).lastStatus == 429 );

            host.advanceTime( 59999 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 ); // the server said a minute

            open = true;
            host.advanceTime( 1 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 3 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).delivered == 1 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testRegistrationWithoutBody()
        {
            // A host that does not pass the body cannot deliver a token. The
            // client must treat that as a failure, not send events without one.
            TestHost host;
            host.setAnswer( 200 );

            Client client( Detail::makeRegistrationDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
            client.track( "waiting" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).registered == 0 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 1 );

            // Nor does it take a token that would break the header or the state.
            TestHost odd;

            odd.setScript( []( const RequestDesc & _request, ResponseDesc * const _response )
            {
                PLAYMETRY_UNUSED( _request );

                Detail::answerToken( _response, "two words" );
            } );

            Client careful( Detail::makeRegistrationDesc(), odd.makeSend(), odd.makeSystemClock(), odd.makeMonotonicClock() );
            careful.track( "waiting" );
            careful.flush();
            PLAYMETRY_TEST_CHECK( odd.getRequestCount() == 1 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( careful ).registered == 0 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testServerWithoutInstallTokens()
        {
            // A server without install tokens answers 404: the build token is
            // used, as if registerUrl were not set. When the server turns
            // them on later, its 401 brings the client to register.
            TestHost host;
            bool tokensOn = false;

            host.setScript( [&tokensOn]( const RequestDesc & _request, ResponseDesc * const _response )
            {
                String authorization = Detail::getHeader( _request, "Authorization" );

                if( Detail::isRegistration( _request ) == true )
                {
                    if( tokensOn == false )
                    {
                        _response->status = 404;
                        _response->body = "{\"install_tokens\":false}";

                        return;
                    }

                    Detail::answerToken( _response, "pmi1.new.signature" );

                    return;
                }

                String expected = tokensOn == true ? "Bearer pmi1.new.signature" : "Bearer build-token";

                _response->status = authorization == expected ? 200 : 401;
            } );

            Client client( Detail::makeRegistrationDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
            client.track( "one" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 );
            PLAYMETRY_TEST_CHECK( Detail::getHeader( host.getRequest( 1 ), "Authorization" ) == "Bearer build-token" );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).delivered == 1 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).registered == 0 );

            client.track( "two" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 3 ); // no second question about registration
            PLAYMETRY_TEST_CHECK( Detail::hasText( Detail::saveState( client ), "token " ) == false );

            tokensOn = true;
            client.track( "three" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 6 ); // refused, registered, delivered
            PLAYMETRY_TEST_CHECK( Detail::getHeader( host.getRequest( 5 ), "Authorization" ) == "Bearer pmi1.new.signature" );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).delivered == 3 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testRegistrationNotFound()
        {
            // A proxy that lost the route answers 404 as well. That is no
            // reason to go on without a token: the events wait.
            TestHost host;
            host.setAnswer( 404, "<html>nginx</html>" );

            Client client( Detail::makeRegistrationDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
            client.track( "a" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 1 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testDamagedTokenInState()
        {
            // A damaged token line in the state is ignored; the client registers.
            TestHost host;

            host.setScript( []( const RequestDesc & _request, ResponseDesc * const _response )
            {
                _response->status = 200;

                if( Detail::isRegistration( _request ) == false )
                {
                    return;
                }

                _response->body = "{ \"expires_at\": 1, \"token\" : \"pmi1.clean.signature\" }";
            } );

            Client client( Detail::makeRegistrationDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );
            PLAYMETRY_TEST_CHECK( client.restore( "playmetry-state 2\nseq 7\ntoken not a token\"}\n" ) == true );
            client.track( "one" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 );
            PLAYMETRY_TEST_CHECK( Detail::isRegistration( host.getRequest( 0 ) ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( host.getRequest( 0 ).body, "previous" ) == false );
            PLAYMETRY_TEST_CHECK( Detail::getHeader( host.getRequest( 1 ), "Authorization" ) == "Bearer pmi1.clean.signature" );
            PLAYMETRY_TEST_CHECK( Detail::hasText( host.getRequest( 1 ).body, "\"seq\":8" ) == true );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testBuildTokenAlone()
        {
            // Without registerUrl the build token signs the events.
            TestHost host;
            ClientDesc desc = Detail::makeDesc();
            desc.token = TEST_BUILD_TOKEN;
            Client client( desc, host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            client.track( "one" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 );
            PLAYMETRY_TEST_CHECK( Detail::getHeader( host.getRequest( 0 ), "Authorization" ) == "Bearer build-token" );

            // A token in the state means nothing to such a client.
            host.setAnswer( 401 );
            PLAYMETRY_TEST_CHECK( client.restore( "playmetry-state 2\nseq 1\ntoken pmi1.old.signature\n" ) == true );
            client.track( "two" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 );
            PLAYMETRY_TEST_CHECK( Detail::getHeader( host.getRequest( 1 ), "Authorization" ) == "Bearer build-token" );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 1 ); // and a 401 is a pause, not a registration
        }
        //////////////////////////////////////////////////////////////////////////
        static ProductDesc makeProduct( const String & _id, double _price )
        {
            ProductDesc product;
            product.id = _id;
            product.price = _price;
            product.currency = "EUR";

            return product;
        }
        //////////////////////////////////////////////////////////////////////////
        static PurchaseDesc makePurchase( const String & _transactionId, const String & _productId )
        {
            PurchaseDesc purchase;
            purchase.transactionId = _transactionId;
            purchase.productId = _productId;

            return purchase;
        }
        //////////////////////////////////////////////////////////////////////////
        static void testPurchase()
        {
            TestHost host;
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            client.setProduct( Detail::makeProduct( "coins", 1.25 ) );

            PurchaseDesc purchase = Detail::makePurchase( "T-1", "coins" );
            purchase.quantity = 3;

            PLAYMETRY_TEST_CHECK( client.trackPurchase( purchase ) == true );
            PLAYMETRY_TEST_CHECK( client.trackPurchase( purchase ) == false ); // the store repeats itself

            // Another product of the same transaction is another purchase.
            client.setProduct( Detail::makeProduct( "lives", 0.5 ) );
            PLAYMETRY_TEST_CHECK( client.trackPurchase( Detail::makePurchase( "T-1", "lives" ) ) == true );

            PurchaseDesc nothing = Detail::makePurchase( "T-2", "coins" );
            nothing.quantity = 0;

            PLAYMETRY_TEST_CHECK( client.trackPurchase( nothing ) == false );
            PLAYMETRY_TEST_CHECK( client.trackPurchase( Detail::makePurchase( "", "coins" ) ) == false );
            PLAYMETRY_TEST_CHECK( client.trackPurchase( Detail::makePurchase( "T-3", "" ) ) == false );

            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 ); // money does not wait for a full batch

            const String & body = host.getRequest( 0 ).body;
            PLAYMETRY_TEST_CHECK( Detail::countText( body, "\"name\":\"purchase\"" ) == 2 );
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"params\":{\"amount\":3.75,\"currency\":\"EUR\",\"product_id\":\"coins\",\"transaction_id\":\"T-1\",\"quantity\":3}" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"product_id\":\"lives\"" ) == true );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testPurchaseBeforePrice()
        {
            TestHost host;
            String state;
            Timestamp bought = 0;

            {
                Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

                bought = host.getTimestamp();

                // The ids of a store are not ours to choose.
                PLAYMETRY_TEST_CHECK( client.trackPurchase( Detail::makePurchase( "T 1\n\xd0\x9f", "coins big" ) ) == true );

                // Not a price: nothing to ask, nothing to tell the currency.
                ProductDesc broken = Detail::makeProduct( "coins big", -1.0 );
                client.setProduct( broken );
                broken.price = 1.0;
                broken.currency = "";
                client.setProduct( broken );

                client.flush();
                PLAYMETRY_TEST_CHECK( host.getRequestCount() == 0 );
                PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).heldPurchases == 1 );
                PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).tracked == 0 );
                PLAYMETRY_TEST_CHECK( client.hasUnsavedChanges() == true );

                state = Detail::saveState( client );
            }

            // The game was closed before the store told its prices.
            host.advanceTime( 5000 );

            {
                Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

                PLAYMETRY_TEST_CHECK( client.restore( state ) == true );
                PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).heldPurchases == 1 );

                // The store repeats what it was not confirmed.
                PLAYMETRY_TEST_CHECK( client.trackPurchase( Detail::makePurchase( "T 1\n\xd0\x9f", "coins big" ) ) == false );

                client.setProduct( Detail::makeProduct( "coins", 9.0 ) );
                PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).heldPurchases == 1 );

                client.setProduct( Detail::makeProduct( "coins big", 4.5 ) );
                PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).heldPurchases == 0 );

                client.tick();
                PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 );

                const String & body = host.getRequest( 0 ).body;
                PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"ts\":" + std::to_string( bought ) + "," ) == true );
                PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"transaction_id\":\"T 1\\n\xd0\x9f\"" ) == true );
                PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"amount\":4.5" ) == true );
            }
        }
        //////////////////////////////////////////////////////////////////////////
        static void testHeldPurchaseOnServerClock()
        {
            TestHost host;
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            // The device is an hour behind.
            host.setServerTimestamp( host.getTimestamp() + 3600000 );

            Timestamp bought = host.getServerTimestamp();
            client.trackPurchase( Detail::makePurchase( "T-1", "coins" ) );

            host.advanceTime( 1000 );
            client.track( "level_start" );
            client.flush();

            host.advanceTime( 1000 );
            client.setProduct( Detail::makeProduct( "coins", 1.0 ) );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 );

            const String & body = host.getRequest( 1 ).body;
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"clock\":\"server\"" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"ts\":" + std::to_string( bought ) + "," ) == true );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testHeldPurchaseLimit()
        {
            TestHost host;
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            for( uint32_t index = 0; index != 100; ++index )
            {
                client.trackPurchase( Detail::makePurchase( "T-" + std::to_string( index ), "gone" ) );
            }

            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).heldPurchases == 64 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testDamagedPurchaseInState()
        {
            const Char * const lines[] = {
                "purchase device 1000 1 7g 61",
                "purchase device 1000 1 616 61",
                "purchase device 1000 0 61 61",
                "purchase device 1000 4294967296 61 61",
                "purchase device x 1 61 61",
                "purchase nobody 1000 1 61 61",
                "purchase device 1000 1 61",
                "purchase device 1000 1  61",
                "purchase"
            };

            for( const Char * line : lines )
            {
                TestHost host;
                Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

                String state = "playmetry-state 2\nseq 7\n";
                state.append( line );
                state.append( "\npurchase device 1000 1 62 62\n" );

                PLAYMETRY_TEST_CHECK( client.restore( state ) == true );
                PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).heldPurchases == 1 );
            }
        }
        //////////////////////////////////////////////////////////////////////////
        static void testAdRevenue()
        {
            TestHost host;
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            AdRevenueDesc revenue;
            revenue.amount = 0.0125;
            revenue.network = "AdMob Network";
            revenue.format = "rewarded";
            revenue.placement = "daily_bonus";
            client.trackAdRevenue( revenue );

            AdRevenueDesc unknown;
            unknown.amount = -1.0;
            client.trackAdRevenue( unknown );

            unknown.amount = std::nan( "" );
            client.trackAdRevenue( unknown );

            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 0 ); // cents may wait for company

            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 );

            const String & body = host.getRequest( 0 ).body;
            PLAYMETRY_TEST_CHECK( Detail::countText( body, "\"name\":\"ad_revenue\"" ) == 3 );
            PLAYMETRY_TEST_CHECK( Detail::hasText( body, "\"currency\":\"USD\",\"network\":\"AdMob Network\",\"format\":\"rewarded\",\"placement\":\"daily_bonus\"}" ) == true );
            PLAYMETRY_TEST_CHECK( Detail::countText( body, "{\"amount\":0,\"currency\":\"USD\",\"network\":\"unknown\",\"format\":\"unknown\"}" ) == 2 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testConsent()
        {
            TestHost host;
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            client.track( "level_start" );
            client.trackPurchase( Detail::makePurchase( "T-1", "coins" ) );

            String state = Detail::saveState( client );

            host.setHold( true );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 );

            client.track( "level_finish" );
            client.setConsent( false );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 0 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).heldPurchases == 0 );
            PLAYMETRY_TEST_CHECK( client.hasUnsavedChanges() == true );
            PLAYMETRY_TEST_CHECK( Detail::hasText( Detail::saveState( client ), "event" ) == false );

            // The answer comes to a queue that is no longer there.
            host.release( 200 );
            host.setHold( false );

            client.track( "level_start" );
            client.trackAdRevenue( AdRevenueDesc() );
            client.setProduct( Detail::makeProduct( "coins", 1.0 ) );
            PLAYMETRY_TEST_CHECK( client.trackPurchase( Detail::makePurchase( "T-2", "coins" ) ) == false );
            PLAYMETRY_TEST_CHECK( client.restore( state ) == true );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 );
            PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 0 );

            client.setConsent( true );
            client.track( "level_start" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 );
            PLAYMETRY_TEST_CHECK( Detail::countText( host.getRequest( 1 ).body, "\"name\"" ) == 1 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testRetryAfterInBody()
        {
            TestHost host;
            Client client( Detail::makeDesc(), host.makeSend(), host.makeSystemClock(), host.makeMonotonicClock() );

            host.setAnswer( 429, "{\"error\":\"slow down\",\"retry_after_ms\":60000}" );

            client.track( "level_start" );
            client.flush();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 );

            host.advanceTime( 59999 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 1 );

            host.advanceTime( 1 );
            client.tick();
            PLAYMETRY_TEST_CHECK( host.getRequestCount() == 2 );
        }
        //////////////////////////////////////////////////////////////////////////
        static void testThreads()
        {
            // The host answers from its own threads while the game keeps tracking.
            uint64_t eventCount = 2000;

            std::mutex guard;
            std::vector<std::thread> workers;
            uint64_t sent = 0;

            {
                ClientDesc desc = Detail::makeDesc();
                desc.batchEvents = 10;

                Client client( desc, [&guard, &workers, &sent]( const RequestDesc & _request, const LambdaResponse & _response )
                {
                    size_t events = Detail::countText( _request.body, "\"name\":" );

                    std::lock_guard<std::mutex> lock( guard );

                    sent += events;

                    workers.emplace_back( [_response]()
                    {
                        ResponseDesc response;
                        response.status = 200;

                        _response( response );
                    } );
                } );

                std::thread producer( [&client, eventCount]()
                {
                    for( uint64_t index = 0; index != eventCount; ++index )
                    {
                        client.track( "e", {{"i", index}} );
                    }
                } );

                for( uint32_t attempt = 0; attempt != 20000 && Detail::getStatistics( client ).delivered != eventCount; ++attempt )
                {
                    client.flush();

                    std::this_thread::yield();
                }

                producer.join();

                for( uint32_t attempt = 0; attempt != 200000 && Detail::getStatistics( client ).delivered != eventCount; ++attempt )
                {
                    client.flush();

                    std::this_thread::yield();
                }

                PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).delivered == eventCount );
                PLAYMETRY_TEST_CHECK( Detail::getStatistics( client ).queued == 0 );
            }

            std::lock_guard<std::mutex> lock( guard );

            for( std::thread & worker : workers )
            {
                worker.join();
            }

            PLAYMETRY_TEST_CHECK( sent == eventCount );
        }
        //////////////////////////////////////////////////////////////////////////
    }
    //////////////////////////////////////////////////////////////////////////
}
//////////////////////////////////////////////////////////////////////////
int main()
{
    Playmetry::Detail::testBatching();
    Playmetry::Detail::testIdsAndEscaping();
    Playmetry::Detail::testValues();
    Playmetry::Detail::testRealUnderLocale();
    Playmetry::Detail::testJson();
    Playmetry::Detail::testIdentity();
    Playmetry::Detail::testRetry();
    Playmetry::Detail::testRetryBounds();
    Playmetry::Detail::testRetryJitter();
    Playmetry::Detail::testRefusal();
    Playmetry::Detail::testRequestInTheAirAndOverflow();
    Playmetry::Detail::testAnswerAfterClient();
    Playmetry::Detail::testBatchLimits();
    Playmetry::Detail::testCaptivePortal();
    Playmetry::Detail::testServerVerdict();
    Playmetry::Detail::testSilentHost();
    Playmetry::Detail::testDateChanged();
    Playmetry::Detail::testServerClock();
    Playmetry::Detail::testSlowAnswer();
    Playmetry::Detail::testHostTimestamp();
    Playmetry::Detail::testClockOverLaunches();
    Playmetry::Detail::testSentEventOverLaunches();
    Playmetry::Detail::testUnsavedChanges();
    Playmetry::Detail::testInstallTaken();
    Playmetry::Detail::testSaveRestore();
    Playmetry::Detail::testInstallToken();
    Playmetry::Detail::testInstallTokenRefusedAtOnce();
    Playmetry::Detail::testRegistrationRefused();
    Playmetry::Detail::testRegistrationWithoutBody();
    Playmetry::Detail::testServerWithoutInstallTokens();
    Playmetry::Detail::testRegistrationNotFound();
    Playmetry::Detail::testDamagedTokenInState();
    Playmetry::Detail::testBuildTokenAlone();
    Playmetry::Detail::testPurchase();
    Playmetry::Detail::testPurchaseBeforePrice();
    Playmetry::Detail::testHeldPurchaseOnServerClock();
    Playmetry::Detail::testHeldPurchaseLimit();
    Playmetry::Detail::testDamagedPurchaseInState();
    Playmetry::Detail::testAdRevenue();
    Playmetry::Detail::testConsent();
    Playmetry::Detail::testRetryAfterInBody();
    Playmetry::Detail::testThreads();

    uint32_t failureCount = Playmetry::Helper::getTestFailureCount();

    if( failureCount != 0 )
    {
        std::fprintf( stderr, "playmetry: %u checks failed\n"
            , failureCount
        );

        return EXIT_FAILURE;
    }

    std::printf( "playmetry: all checks passed\n" );

    return EXIT_SUCCESS;
}

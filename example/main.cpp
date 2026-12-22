// The smallest complete program that delivers events: the library, a host on
// libcurl and a file for the state. A game engine replaces the two marked
// parts with its own HTTP service and its own storage.
//
//   playmetry-example SERVER PROJECT [PLAN_ID] [BUILD_TOKEN]
//
// The build token only registers this install, and the events go under the
// install token the server answers with. The published plan must describe the
// events below.

#include "CurlHelper.h"

#include "Playmetry/Playmetry.h"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>
#include <string>

namespace PlaymetryExample
{
    //////////////////////////////////////////////////////////////////////////
    const Playmetry::Char * const STATE_FILE_PATH = "playmetry-example.state";
    //////////////////////////////////////////////////////////////////////////
    namespace Detail
    {
        //////////////////////////////////////////////////////////////////////////
        static const Playmetry::Char * getArgument( int _argc, char ** _argv, int _index )
        {
            if( _index >= _argc )
            {
                return "";
            }

            return _argv[_index];
        }
        //////////////////////////////////////////////////////////////////////////
        static void loadState( Playmetry::String * const _state )
        {
            std::ifstream file( STATE_FILE_PATH, std::ios::binary );

            std::stringstream stream;
            stream << file.rdbuf();

            *_state = stream.str();
        }
        //////////////////////////////////////////////////////////////////////////
        static void saveState( const Playmetry::String & _state )
        {
            std::ofstream file( STATE_FILE_PATH, std::ios::binary | std::ios::trunc );

            file << _state;
        }
        //////////////////////////////////////////////////////////////////////////
    }
    //////////////////////////////////////////////////////////////////////////
    static int run( int _argc, char ** _argv )
    {
        int requiredArguments = 3;

        if( _argc < requiredArguments )
        {
            std::fprintf( stderr, "usage: %s SERVER PROJECT [PLAN_ID] [BUILD_TOKEN]\n"
                , _argv[0]
            );

            return 2;
        }

        std::time_t launchTime = std::time( nullptr );

        Playmetry::String server = Detail::getArgument( _argc, _argv, 1 );

        Playmetry::ClientDesc desc;
        desc.url = server + "/v1/ingest";
        desc.registerUrl = server + "/v1/register";
        desc.project = Detail::getArgument( _argc, _argv, 2 );
        desc.plan = Detail::getArgument( _argc, _argv, 3 );
        desc.token = Detail::getArgument( _argc, _argv, 4 );
        desc.environment = "dev";
        desc.installId = "example-install";
        desc.sessionId = "example-session-" + std::to_string( launchTime );
        desc.platform = "win";
        desc.appVersion = "0.0.1";
        desc.build = "1";

        // Part one: how a request leaves the device.
        Playmetry::Client client( desc, &Helper::sendCurlRequest );

        // Part two: the state between launches. Here it is a file next to
        // the program; an engine keeps it wherever it keeps its settings.
        Playmetry::String loadedState;
        Detail::loadState( &loadedState );

        client.restore( loadedState );

        client.track( "level_start", {{"level", 3}, {"mode", "hard"}} );
        client.track( "hint_use", {{"source", "button"}, {"free", true}} );

        // The store told about the purchase before the price: it waits.
        Playmetry::PurchaseDesc purchase;
        purchase.transactionId = "cpp-" + desc.sessionId;
        purchase.productId = "coins_100";

        client.trackPurchase( purchase );

        Playmetry::ProductDesc product;
        product.id = "coins_100";
        product.price = 4.99;
        product.currency = "EUR";

        client.setProduct( product );

        Playmetry::AdRevenueDesc revenue;
        revenue.amount = 0.0125;
        revenue.network = "AdMob";
        revenue.format = "rewarded";

        client.trackAdRevenue( revenue );

        // Deliberately not as planned: the server takes the first without the
        // surprise and does not take the second at all.
        client.track( "hint_use", {{"source", "shop"}, {"free", false}, {"surprise", "x"}} );
        client.track( "not_in_plan", {{"ratio", 0.25}} );

        client.flush();

        Playmetry::StatisticsDesc statistics;
        client.getStatistics( &statistics );

        std::printf( "tracked %llu, delivered %llu, waiting %zu, refused %llu, trimmed %llu, registered %llu, last status %d\n"
            , static_cast<unsigned long long>(statistics.tracked)
            , static_cast<unsigned long long>(statistics.delivered)
            , statistics.queued
            , static_cast<unsigned long long>(statistics.refused)
            , static_cast<unsigned long long>(statistics.trimmed)
            , static_cast<unsigned long long>(statistics.registered)
            , statistics.lastStatus
        );

        Playmetry::String savedState;
        client.save( &savedState );

        Detail::saveState( savedState );

        if( statistics.queued != 0 )
        {
            return EXIT_FAILURE;
        }

        return EXIT_SUCCESS;
    }
    //////////////////////////////////////////////////////////////////////////
}
//////////////////////////////////////////////////////////////////////////
int main( int argc, char ** argv )
{
    int code = PlaymetryExample::run( argc, argv );

    return code;
}

#include "ScenarioRunner.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>

//////////////////////////////////////////////////////////////////////////
// Performs every scenario of the folder given as the argument.
int main( int _argc, char ** _argv )
{
    if( _argc != 2 )
    {
        std::fprintf( stderr, "usage: PlaymetryScenarios <playmetry-sdk-scenarios/scenarios>\n" );

        return EXIT_FAILURE;
    }

    std::vector<std::filesystem::path> paths;

    for( const std::filesystem::directory_entry & entry : std::filesystem::directory_iterator( _argv[1] ) )
    {
        if( entry.path().extension() == ".txt" )
        {
            paths.push_back( entry.path() );
        }
    }

    std::sort( paths.begin(), paths.end() );

    uint32_t failureCount = 0;

    for( const std::filesystem::path & path : paths )
    {
        std::ifstream file( path );
        std::string text( (std::istreambuf_iterator<char>( file )), std::istreambuf_iterator<char>() );

        Playmetry::ScenarioRunner runner( path.filename().string() );

        failureCount += runner.run( text );
    }

    if( paths.empty() == true || failureCount != 0 )
    {
        std::fprintf( stderr, "cpp: %u expectations failed in %zu scenarios\n"
            , failureCount
            , paths.size()
        );

        return EXIT_FAILURE;
    }

    std::printf( "cpp: all %zu scenarios passed\n"
        , paths.size()
    );

    return EXIT_SUCCESS;
}

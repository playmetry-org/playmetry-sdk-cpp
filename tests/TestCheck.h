#pragma once

#include "Playmetry/Config/Char.h"

namespace Playmetry
{
    namespace Helper
    {
        //////////////////////////////////////////////////////////////////////////
        void reportTestFailure( const Char * _file, int32_t _line, const Char * _condition );
        uint32_t getTestFailureCount();
        //////////////////////////////////////////////////////////////////////////
    }
}
//////////////////////////////////////////////////////////////////////////
#define PLAYMETRY_TEST_CHECK( Condition ) \
    do \
    { \
        if( static_cast<bool>(Condition) == false ) \
        { \
            Playmetry::Helper::reportTestFailure( __FILE__, __LINE__, #Condition ); \
        } \
    } while( false )
//////////////////////////////////////////////////////////////////////////

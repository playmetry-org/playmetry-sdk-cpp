#pragma once

#include "Playmetry/Config/String.h"
#include "Playmetry/Config/StringView.h"

namespace Playmetry
{
    namespace Helper
    {
        //////////////////////////////////////////////////////////////////////////
        // Appends the two lowercase hexadecimal digits of the byte.
        void writeHexByte( String * const _out, uint8_t _byte );
        //////////////////////////////////////////////////////////////////////////
        // A text as digits only, whatever characters it has.
        void writeHexText( String * const _out, StringView _text );
        bool readHexText( StringView _digits, String * const _text );
        //////////////////////////////////////////////////////////////////////////
    }
}

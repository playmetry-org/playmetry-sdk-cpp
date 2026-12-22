#pragma once

#include "Playmetry/Value.h"

#include "Playmetry/Config/String.h"
#include "Playmetry/Config/StringView.h"

namespace Playmetry
{
    namespace Helper
    {
        //////////////////////////////////////////////////////////////////////////
        void writeJsonText( String * const _out, StringView _text );
        void writeJsonNumber( String * const _out, int64_t _number );
        void writeJsonNumber( String * const _out, uint64_t _number );
        void writeJsonReal( String * const _out, double _real );
        void writeJsonValue( String * const _out, const Value & _value );
        //////////////////////////////////////////////////////////////////////////
        // Appends `,"name":"text"`, and nothing at all when the text is empty.
        void writeJsonField( String * const _out, StringView _name, StringView _text );
        //////////////////////////////////////////////////////////////////////////
        // These read one field of a flat JSON object: the server's answers
        // are such. Escapes in a text are not decoded, which is enough for an
        // install token: it has no characters JSON would escape.
        bool readJsonText( StringView _json, StringView _name, String * const _text );
        bool readJsonNumber( StringView _json, StringView _name, uint64_t * const _number );
        bool readJsonBoolean( StringView _json, StringView _name, bool * const _value );
        bool hasJsonField( StringView _json, StringView _name );
        //////////////////////////////////////////////////////////////////////////
        // Decimal digits and nothing else.
        bool readNumber( StringView _text, uint64_t * const _number );
        //////////////////////////////////////////////////////////////////////////
    }
}

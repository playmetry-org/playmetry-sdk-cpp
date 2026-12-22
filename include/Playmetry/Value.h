#pragma once

#include "Playmetry/ValueType.h"

#include "Playmetry/Config/Char.h"
#include "Playmetry/Config/String.h"
#include "Playmetry/Config/StringView.h"

namespace Playmetry
{
    // One event parameter: a flag, a number or a text.
    class Value
    {
    public:
        Value();
        Value( bool _value );
        // Every built-in integer type has an overload of its own: with the
        // fixed-width aliases alone a call with long or long long is
        // ambiguous on the platforms where the alias is the other one.
        Value( int _value );
        Value( unsigned int _value );
        Value( long _value );
        Value( unsigned long _value );
        Value( long long _value );
        Value( unsigned long long _value );
        Value( float _value );
        Value( double _value );
        Value( const Char * _value );
        Value( const String & _value );
        Value( StringView _value );
        ~Value();

    public:
        EValueType getType() const;

    public:
        bool getBoolean() const;
        int64_t getInteger() const;
        uint64_t getUnsigned() const;
        double getReal() const;
        const String & getText() const;

    protected:
        EValueType m_type;

        bool m_boolean;
        int64_t m_integer;
        uint64_t m_unsigned;
        double m_real;
        String m_text;
    };
}

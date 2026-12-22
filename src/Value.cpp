#include "Playmetry/Value.h"

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    Value::Value()
        : m_type( EVT_NULL )
        , m_boolean( false )
        , m_integer( 0 )
        , m_unsigned( 0 )
        , m_real( 0.0 )
    {
    }
    //////////////////////////////////////////////////////////////////////////
    Value::Value( bool _value )
        : m_type( EVT_BOOLEAN )
        , m_boolean( _value )
        , m_integer( 0 )
        , m_unsigned( 0 )
        , m_real( 0.0 )
    {
    }
    //////////////////////////////////////////////////////////////////////////
    Value::Value( int _value )
        : Value( static_cast<long long>(_value) )
    {
    }
    //////////////////////////////////////////////////////////////////////////
    Value::Value( unsigned int _value )
        : Value( static_cast<unsigned long long>(_value) )
    {
    }
    //////////////////////////////////////////////////////////////////////////
    Value::Value( long _value )
        : Value( static_cast<long long>(_value) )
    {
    }
    //////////////////////////////////////////////////////////////////////////
    Value::Value( unsigned long _value )
        : Value( static_cast<unsigned long long>(_value) )
    {
    }
    //////////////////////////////////////////////////////////////////////////
    Value::Value( long long _value )
        : m_type( EVT_INTEGER )
        , m_boolean( false )
        , m_integer( static_cast<int64_t>(_value) )
        , m_unsigned( 0 )
        , m_real( 0.0 )
    {
    }
    //////////////////////////////////////////////////////////////////////////
    Value::Value( unsigned long long _value )
        : m_type( EVT_UNSIGNED )
        , m_boolean( false )
        , m_integer( 0 )
        , m_unsigned( static_cast<uint64_t>(_value) )
        , m_real( 0.0 )
    {
    }
    //////////////////////////////////////////////////////////////////////////
    Value::Value( float _value )
        : Value( static_cast<double>(_value) )
    {
    }
    //////////////////////////////////////////////////////////////////////////
    Value::Value( double _value )
        : m_type( EVT_REAL )
        , m_boolean( false )
        , m_integer( 0 )
        , m_unsigned( 0 )
        , m_real( _value )
    {
    }
    //////////////////////////////////////////////////////////////////////////
    Value::Value( const Char * _value )
        : m_type( EVT_TEXT )
        , m_boolean( false )
        , m_integer( 0 )
        , m_unsigned( 0 )
        , m_real( 0.0 )
    {
        if( _value == nullptr )
        {
            return;
        }

        m_text.assign( _value );
    }
    //////////////////////////////////////////////////////////////////////////
    Value::Value( const String & _value )
        : m_type( EVT_TEXT )
        , m_boolean( false )
        , m_integer( 0 )
        , m_unsigned( 0 )
        , m_real( 0.0 )
        , m_text( _value )
    {
    }
    //////////////////////////////////////////////////////////////////////////
    Value::Value( StringView _value )
        : m_type( EVT_TEXT )
        , m_boolean( false )
        , m_integer( 0 )
        , m_unsigned( 0 )
        , m_real( 0.0 )
        , m_text( _value )
    {
    }
    //////////////////////////////////////////////////////////////////////////
    Value::~Value()
    {
    }
    //////////////////////////////////////////////////////////////////////////
    EValueType Value::getType() const
    {
        return m_type;
    }
    //////////////////////////////////////////////////////////////////////////
    bool Value::getBoolean() const
    {
        return m_boolean;
    }
    //////////////////////////////////////////////////////////////////////////
    int64_t Value::getInteger() const
    {
        return m_integer;
    }
    //////////////////////////////////////////////////////////////////////////
    uint64_t Value::getUnsigned() const
    {
        return m_unsigned;
    }
    //////////////////////////////////////////////////////////////////////////
    double Value::getReal() const
    {
        return m_real;
    }
    //////////////////////////////////////////////////////////////////////////
    const String & Value::getText() const
    {
        return m_text;
    }
    //////////////////////////////////////////////////////////////////////////
}

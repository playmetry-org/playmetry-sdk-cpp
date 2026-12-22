#include "JsonHelper.h"

#include "HexHelper.h"

#include "Playmetry/Config/Char.h"

#include <cmath>
#include <cstdio>
#include <string>

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    const Char * const JSON_REAL_MARKS = "+-.eE";
    const Char * const JSON_GAPS = " \t\r\n";
    const Char * const JSON_DIGITS = "0123456789";
    const Char * const JSON_NULL = "null";
    const Char * const JSON_TRUE = "true";
    const Char * const JSON_FALSE = "false";
    //////////////////////////////////////////////////////////////////////////
    namespace Helper
    {
        //////////////////////////////////////////////////////////////////////////
        namespace Detail
        {
            //////////////////////////////////////////////////////////////////////////
            static void writeJsonSymbol( String * const _out, Char _symbol )
            {
                uint8_t code = static_cast<uint8_t>(_symbol);

                uint8_t firstPrintableCode = 0x20;

                if( code >= firstPrintableCode )
                {
                    _out->push_back( _symbol );

                    return;
                }

                _out->append( "\\u00" );

                Helper::writeHexByte( _out, code );
            }
            //////////////////////////////////////////////////////////////////////////
            static bool isRealSymbol( Char _symbol )
            {
                if( _symbol >= '0' && _symbol <= '9' )
                {
                    return true;
                }

                StringView marks = JSON_REAL_MARKS;

                if( marks.find( _symbol ) == StringView::npos )
                {
                    return false;
                }

                return true;
            }
            //////////////////////////////////////////////////////////////////////////
            static size_t skipJsonGaps( StringView _json, size_t _position )
            {
                StringView gaps = JSON_GAPS;

                size_t position = _json.find_first_not_of( gaps, _position );

                if( position == StringView::npos )
                {
                    return _json.size();
                }

                return position;
            }
            //////////////////////////////////////////////////////////////////////////
            // Finds where the value of a field begins. The same text may also
            // stand as a value, so every place is tried.
            static bool findJsonValue( StringView _json, StringView _name, size_t * const _position )
            {
                size_t jsonSize = _json.size();

                String key;
                Helper::writeJsonText( &key, _name );

                size_t keySize = key.size();

                for( size_t keyPosition = _json.find( key ); keyPosition != StringView::npos; keyPosition = _json.find( key, keyPosition + keySize ) )
                {
                    size_t colonPosition = Detail::skipJsonGaps( _json, keyPosition + keySize );

                    if( colonPosition == jsonSize )
                    {
                        return false;
                    }

                    if( _json[colonPosition] != ':' )
                    {
                        continue;
                    }

                    size_t valuePosition = Detail::skipJsonGaps( _json, colonPosition + 1 );

                    if( valuePosition == jsonSize )
                    {
                        return false;
                    }

                    *_position = valuePosition;

                    return true;
                }

                return false;
            }
            //////////////////////////////////////////////////////////////////////////
        }
        //////////////////////////////////////////////////////////////////////////
        void writeJsonText( String * const _out, StringView _text )
        {
            _out->push_back( '"' );

            for( Char symbol : _text )
            {
                switch( symbol )
                {
                case '"':
                    {
                        _out->append( "\\\"" );
                    }break;
                case '\\':
                    {
                        _out->append( "\\\\" );
                    }break;
                case '\n':
                    {
                        _out->append( "\\n" );
                    }break;
                case '\r':
                    {
                        _out->append( "\\r" );
                    }break;
                case '\t':
                    {
                        _out->append( "\\t" );
                    }break;
                default:
                    {
                        Detail::writeJsonSymbol( _out, symbol );
                    }break;
                }
            }

            _out->push_back( '"' );
        }
        //////////////////////////////////////////////////////////////////////////
        void writeJsonNumber( String * const _out, int64_t _number )
        {
            String text = std::to_string( _number );

            _out->append( text );
        }
        //////////////////////////////////////////////////////////////////////////
        void writeJsonNumber( String * const _out, uint64_t _number )
        {
            String text = std::to_string( _number );

            _out->append( text );
        }
        //////////////////////////////////////////////////////////////////////////
        void writeJsonReal( String * const _out, double _real )
        {
            if( std::isfinite( _real ) == false )
            {
                // JSON has no NaN and no infinity; an absent value is honest.
                _out->append( JSON_NULL );

                return;
            }

            // 17 significant digits bring any double back exactly.
            constexpr size_t textCapacity = 32;
            Char text[textCapacity];
            int length = std::snprintf( text, textCapacity, "%.17g", _real );

            if( length <= 0 )
            {
                _out->append( JSON_NULL );

                return;
            }

            // The host may run under a C locale whose decimal separator is
            // not a point, and it may take more than one byte. JSON takes
            // only a point.
            bool separator = false;

            for( int index = 0; index != length; ++index )
            {
                Char symbol = text[index];

                if( Detail::isRealSymbol( symbol ) == true )
                {
                    _out->push_back( symbol );

                    separator = false;

                    continue;
                }

                if( separator == true )
                {
                    continue;
                }

                _out->push_back( '.' );

                separator = true;
            }
        }
        //////////////////////////////////////////////////////////////////////////
        void writeJsonValue( String * const _out, const Value & _value )
        {
            EValueType type = _value.getType();

            switch( type )
            {
            case EVT_NULL:
                {
                    _out->append( JSON_NULL );
                }break;
            case EVT_BOOLEAN:
                {
                    bool value = _value.getBoolean();

                    const Char * text = value == true ? JSON_TRUE : JSON_FALSE;

                    _out->append( text );
                }break;
            case EVT_INTEGER:
                {
                    int64_t value = _value.getInteger();

                    Helper::writeJsonNumber( _out, value );
                }break;
            case EVT_UNSIGNED:
                {
                    uint64_t value = _value.getUnsigned();

                    Helper::writeJsonNumber( _out, value );
                }break;
            case EVT_REAL:
                {
                    double value = _value.getReal();

                    Helper::writeJsonReal( _out, value );
                }break;
            case EVT_TEXT:
                {
                    const String & value = _value.getText();

                    Helper::writeJsonText( _out, value );
                }break;
            }
        }
        //////////////////////////////////////////////////////////////////////////
        void writeJsonField( String * const _out, StringView _name, StringView _text )
        {
            if( _text.empty() == true )
            {
                return;
            }

            _out->push_back( ',' );

            Helper::writeJsonText( _out, _name );

            _out->push_back( ':' );

            Helper::writeJsonText( _out, _text );
        }
        //////////////////////////////////////////////////////////////////////////
        bool readJsonText( StringView _json, StringView _name, String * const _text )
        {
            size_t position;
            if( Detail::findJsonValue( _json, _name, &position ) == false )
            {
                return false;
            }

            if( _json[position] != '"' )
            {
                return false;
            }

            size_t textBegin = position + 1;
            size_t textEnd = _json.find( '"', textBegin );

            if( textEnd == StringView::npos )
            {
                return false;
            }

            StringView text = _json.substr( textBegin, textEnd - textBegin );

            _text->assign( text );

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        bool readJsonNumber( StringView _json, StringView _name, uint64_t * const _number )
        {
            size_t position;
            if( Detail::findJsonValue( _json, _name, &position ) == false )
            {
                return false;
            }

            size_t end = _json.find_first_not_of( JSON_DIGITS, position );

            if( end == StringView::npos )
            {
                // The answer was cut in the middle of the number.
                return false;
            }

            StringView digits = _json.substr( position, end - position );

            if( Helper::readNumber( digits, _number ) == false )
            {
                return false;
            }

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        bool readJsonBoolean( StringView _json, StringView _name, bool * const _value )
        {
            size_t position;
            if( Detail::findJsonValue( _json, _name, &position ) == false )
            {
                return false;
            }

            StringView value = _json.substr( position );

            StringView textTrue = JSON_TRUE;
            StringView textFalse = JSON_FALSE;

            if( value.substr( 0, textTrue.size() ) == textTrue )
            {
                *_value = true;

                return true;
            }

            if( value.substr( 0, textFalse.size() ) == textFalse )
            {
                *_value = false;

                return true;
            }

            return false;
        }
        //////////////////////////////////////////////////////////////////////////
        bool hasJsonField( StringView _json, StringView _name )
        {
            size_t position;
            if( Detail::findJsonValue( _json, _name, &position ) == false )
            {
                return false;
            }

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
        bool readNumber( StringView _text, uint64_t * const _number )
        {
            if( _text.empty() == true )
            {
                return false;
            }

            uint64_t base = 10;
            uint64_t number = 0;

            for( Char symbol : _text )
            {
                if( symbol < '0' || symbol > '9' )
                {
                    return false;
                }

                uint64_t digit = static_cast<uint64_t>(symbol - '0');

                if( number > (UINT64_MAX - digit) / base )
                {
                    return false;
                }

                number = number * base + digit;
            }

            *_number = number;

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
    }
    //////////////////////////////////////////////////////////////////////////
}

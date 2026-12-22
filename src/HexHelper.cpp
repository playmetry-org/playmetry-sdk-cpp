#include "HexHelper.h"

#include "Playmetry/Config/Char.h"

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    const Char * const HEX_DIGITS = "0123456789abcdef";
    //////////////////////////////////////////////////////////////////////////
    namespace Detail
    {
        //////////////////////////////////////////////////////////////////////////
        static bool readHexDigit( Char _symbol, uint8_t * const _digit )
        {
            StringView digits = HEX_DIGITS;

            size_t index = digits.find( _symbol );

            if( index == StringView::npos )
            {
                return false;
            }

            *_digit = static_cast<uint8_t>(index);

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
    }
    //////////////////////////////////////////////////////////////////////////
    namespace Helper
    {
        //////////////////////////////////////////////////////////////////////////
        void writeHexByte( String * const _out, uint8_t _byte )
        {
            Char high = HEX_DIGITS[_byte >> 4];
            Char low = HEX_DIGITS[_byte & 0x0f];

            _out->push_back( high );
            _out->push_back( low );
        }
        //////////////////////////////////////////////////////////////////////////
        void writeHexText( String * const _out, StringView _text )
        {
            for( Char symbol : _text )
            {
                uint8_t byte = static_cast<uint8_t>(symbol);

                Helper::writeHexByte( _out, byte );
            }
        }
        //////////////////////////////////////////////////////////////////////////
        bool readHexText( StringView _digits, String * const _text )
        {
            size_t byteDigits = 2;

            if( _digits.size() % byteDigits != 0 )
            {
                return false;
            }

            String text;

            for( size_t index = 0; index != _digits.size(); index += byteDigits )
            {
                uint8_t high;
                if( Detail::readHexDigit( _digits[index], &high ) == false )
                {
                    return false;
                }

                uint8_t low;
                if( Detail::readHexDigit( _digits[index + 1], &low ) == false )
                {
                    return false;
                }

                uint8_t byte = static_cast<uint8_t>((high << 4) | low);

                text.push_back( static_cast<Char>(byte) );
            }

            _text->swap( text );

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
    }
    //////////////////////////////////////////////////////////////////////////
}

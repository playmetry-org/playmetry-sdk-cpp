#include "CurlHelper.h"

#include "Playmetry/Config/String.h"

#include <curl/curl.h>

namespace PlaymetryExample
{
    //////////////////////////////////////////////////////////////////////////
    const long REQUEST_TIMEOUT_SECONDS = 30;
    const uint64_t MILLISECONDS_IN_SECOND = 1000;
    //////////////////////////////////////////////////////////////////////////
    namespace Helper
    {
        //////////////////////////////////////////////////////////////////////////
        namespace Detail
        {
            //////////////////////////////////////////////////////////////////////////
            static size_t writeResponseBody( char * _data, size_t _size, size_t _count, void * _userdata )
            {
                Playmetry::String * body = static_cast<Playmetry::String *>(_userdata);

                size_t size = _size * _count;

                body->append( _data, size );

                return size;
            }
            //////////////////////////////////////////////////////////////////////////
            static curl_slist * makeHeaders( const Playmetry::VectorHeaders & _headers )
            {
                curl_slist * list = nullptr;

                for( const Playmetry::HeaderDesc & header : _headers )
                {
                    Playmetry::String line = header.name;
                    line.append( ": " );
                    line.append( header.value );

                    list = curl_slist_append( list, line.c_str() );
                }

                return list;
            }
            //////////////////////////////////////////////////////////////////////////
            static void readResponse( CURL * _curl, Playmetry::ResponseDesc * const _response )
            {
                long status = 0;
                curl_easy_getinfo( _curl, CURLINFO_RESPONSE_CODE, &status );

                _response->status = static_cast<int32_t>(status);

                curl_off_t retryAfterSeconds = 0;
                if( curl_easy_getinfo( _curl, CURLINFO_RETRY_AFTER, &retryAfterSeconds ) != CURLE_OK )
                {
                    return;
                }

                if( retryAfterSeconds <= 0 )
                {
                    return;
                }

                _response->retryAfterMilliseconds = static_cast<uint64_t>(retryAfterSeconds) * MILLISECONDS_IN_SECOND;
            }
            //////////////////////////////////////////////////////////////////////////
        }
        //////////////////////////////////////////////////////////////////////////
        void sendCurlRequest( const Playmetry::RequestDesc & _request, const Playmetry::LambdaResponse & _response )
        {
            // The status stays 0 unless an answer comes: for the client that
            // means "no answer at all, keep the events".
            Playmetry::ResponseDesc response;

            CURL * curl = curl_easy_init();

            if( curl == nullptr )
            {
                _response( response );

                return;
            }

            curl_slist * headers = Detail::makeHeaders( _request.headers );

            curl_off_t bodySize = static_cast<curl_off_t>(_request.body.size());

            curl_easy_setopt( curl, CURLOPT_URL, _request.url.c_str() );
            curl_easy_setopt( curl, CURLOPT_HTTPHEADER, headers );
            curl_easy_setopt( curl, CURLOPT_POSTFIELDS, _request.body.data() );
            curl_easy_setopt( curl, CURLOPT_POSTFIELDSIZE_LARGE, bodySize );
            curl_easy_setopt( curl, CURLOPT_TIMEOUT, REQUEST_TIMEOUT_SECONDS );

            // The client reads the body of every answer: there are the time of
            // the server, the install token, the events that were not taken.
            curl_easy_setopt( curl, CURLOPT_WRITEFUNCTION, &Detail::writeResponseBody );
            curl_easy_setopt( curl, CURLOPT_WRITEDATA, &response.body );

            CURLcode code = curl_easy_perform( curl );

            if( code == CURLE_OK )
            {
                Detail::readResponse( curl, &response );
            }

            curl_slist_free_all( headers );
            curl_easy_cleanup( curl );

            _response( response );
        }
        //////////////////////////////////////////////////////////////////////////
    }
    //////////////////////////////////////////////////////////////////////////
}

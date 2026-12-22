#include "ClockHelper.h"

#include <chrono>

#if defined(_WIN32)
#   ifndef WIN32_LEAN_AND_MEAN
#       define WIN32_LEAN_AND_MEAN
#   endif
#   ifndef NOMINMAX
#       define NOMINMAX
#   endif
#   include <windows.h>
#elif defined(__APPLE__) || defined(__linux__)
#   include <time.h>
#endif

namespace Playmetry
{
    namespace Helper
    {
        //////////////////////////////////////////////////////////////////////////
        namespace Detail
        {
            //////////////////////////////////////////////////////////////////////////
            template<class Clock>
            static Timestamp getClockTimestamp()
            {
                typename Clock::duration time = Clock::now().time_since_epoch();
                std::chrono::milliseconds milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(time);

                Timestamp timestamp = static_cast<Timestamp>(milliseconds.count());

                return timestamp;
            }
            //////////////////////////////////////////////////////////////////////////
#if defined(__APPLE__) || defined(__linux__)
            static bool getPosixTimestamp( clockid_t _clock, Timestamp * const _timestamp )
            {
                struct timespec time;
                if( ::clock_gettime( _clock, &time ) != 0 )
                {
                    return false;
                }

                Timestamp seconds = static_cast<Timestamp>(time.tv_sec);
                Timestamp nanoseconds = static_cast<Timestamp>(time.tv_nsec);

                *_timestamp = seconds * 1000 + nanoseconds / 1000000;

                return true;
            }
#endif
            //////////////////////////////////////////////////////////////////////////
        }
        //////////////////////////////////////////////////////////////////////////
        Timestamp getSystemTimestamp()
        {
            Timestamp timestamp = Detail::getClockTimestamp<std::chrono::system_clock>();

            return timestamp;
        }
        //////////////////////////////////////////////////////////////////////////
        Timestamp getMonotonicTimestamp()
        {
#if defined(_WIN32)
            Timestamp timestamp = static_cast<Timestamp>(::GetTickCount64());

            return timestamp;
#else
            // std::chrono::steady_clock stands still in the sleep of an
            // Android device, so the system is asked for the other clock.
#   if defined(__APPLE__)
            clockid_t clock = CLOCK_MONOTONIC_RAW;
#   elif defined(__linux__)
            clockid_t clock = CLOCK_BOOTTIME;
#   endif

#   if defined(__APPLE__) || defined(__linux__)
            Timestamp posixTimestamp;
            if( Detail::getPosixTimestamp( clock, &posixTimestamp ) == true )
            {
                return posixTimestamp;
            }
#   endif

            Timestamp timestamp = Detail::getClockTimestamp<std::chrono::steady_clock>();

            return timestamp;
#endif
        }
        //////////////////////////////////////////////////////////////////////////
    }
}

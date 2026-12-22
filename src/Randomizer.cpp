#include "Randomizer.h"

#include <chrono>

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    namespace Detail
    {
        //////////////////////////////////////////////////////////////////////////
        static uint32_t getLowWord( uint64_t _value )
        {
            uint32_t word = static_cast<uint32_t>(_value & 0xffffffffULL);

            return word;
        }
        //////////////////////////////////////////////////////////////////////////
        static uint32_t getHighWord( uint64_t _value )
        {
            uint32_t word = static_cast<uint32_t>(_value >> 32);

            return word;
        }
        //////////////////////////////////////////////////////////////////////////
    }
    //////////////////////////////////////////////////////////////////////////
    Randomizer::Randomizer()
    {
        // Event ids must differ between devices that start in the same
        // millisecond, and on platforms whose random_device always returns
        // the same sequence. So the seed mixes every source at hand.
        std::random_device device;

        std::chrono::steady_clock::duration steadyTime = std::chrono::steady_clock::now().time_since_epoch();
        std::chrono::system_clock::duration systemTime = std::chrono::system_clock::now().time_since_epoch();

        uint64_t steadyTicks = static_cast<uint64_t>(steadyTime.count());
        uint64_t systemTicks = static_cast<uint64_t>(systemTime.count());
        uint64_t address = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(this));

        std::seed_seq seed{
            static_cast<uint32_t>(device()),
            static_cast<uint32_t>(device()),
            static_cast<uint32_t>(device()),
            static_cast<uint32_t>(device()),
            Detail::getLowWord( steadyTicks ),
            Detail::getHighWord( steadyTicks ),
            Detail::getLowWord( systemTicks ),
            Detail::getHighWord( systemTicks ),
            Detail::getLowWord( address ),
            Detail::getHighWord( address )
        };

        m_engine.seed( seed );
    }
    //////////////////////////////////////////////////////////////////////////
    Randomizer::~Randomizer()
    {
    }
    //////////////////////////////////////////////////////////////////////////
    uint64_t Randomizer::getRandom()
    {
        uint64_t random = m_engine();

        return random;
    }
    //////////////////////////////////////////////////////////////////////////
    uint64_t Randomizer::getRandomBelow( uint64_t _limit )
    {
        if( _limit == 0 )
        {
            return 0;
        }

        uint64_t random = m_engine();

        // The slight preference for small numbers does not matter for a pause.
        uint64_t below = random % _limit;

        return below;
    }
    //////////////////////////////////////////////////////////////////////////
}

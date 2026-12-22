#pragma once

#include "Playmetry/Config/Config.h"

#include <random>

namespace Playmetry
{
    class Randomizer
    {
    public:
        Randomizer();
        ~Randomizer();

    public:
        uint64_t getRandom();

        // A number below the limit; 0 when the limit is 0.
        uint64_t getRandomBelow( uint64_t _limit );

    protected:
        std::mt19937_64 m_engine;
    };
}

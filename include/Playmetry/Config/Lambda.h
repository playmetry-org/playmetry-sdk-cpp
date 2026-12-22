#pragma once

#include "Playmetry/Config/Config.h"

#include <functional>

namespace Playmetry
{
    template<class T = void()>
    using Lambda = std::function<T>;
}

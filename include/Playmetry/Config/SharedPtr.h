#pragma once

#include "Playmetry/Config/Config.h"

#include <memory>
#include <utility>

namespace Playmetry
{
    template<class T>
    using SharedPtr = std::shared_ptr<T>;

    template<class T>
    using WeakPtr = std::weak_ptr<T>;

    template<class T>
    using SharedFromThis = std::enable_shared_from_this<T>;

    namespace Helper
    {
        template<class T, class ... Args>
        SharedPtr<T> makeShared( Args && ... _args )
        {
            SharedPtr<T> ptr = std::make_shared<T>( std::forward<Args>( _args ) ... );

            return ptr;
        }
    }
}

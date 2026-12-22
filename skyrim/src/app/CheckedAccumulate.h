#pragma once

#include <limits>
#include <type_traits>

namespace ogc
{
    // Adds value to total; false (total unchanged) if the sum would overflow.
    template <class T>
    bool CheckedAccumulate(T& total, T value)
    {
        static_assert(std::is_unsigned_v<T>);
        if (value > (std::numeric_limits<T>::max)() - total) {
            return false;
        }
        total += value;
        return true;
    }

}

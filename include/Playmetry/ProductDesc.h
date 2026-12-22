#pragma once

#include "Playmetry/Config/String.h"

namespace Playmetry
{
    // What the store asks for one piece of a product.
    struct ProductDesc
    {
        String id;

        // In whole units of the currency: 4.99, not 499.
        double price = 0.0;

        // Three capital letters of ISO 4217: USD, EUR.
        String currency;
    };
}

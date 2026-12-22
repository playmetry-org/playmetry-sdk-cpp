#pragma once

#include "Playmetry/Config/String.h"

namespace Playmetry
{
    // One product of one paid transaction.
    struct PurchaseDesc
    {
        // The number the store gave to the transaction. The server counts a
        // transaction once, however many times it is told about it.
        String transactionId;

        String productId;

        uint32_t quantity = 1;
    };
}

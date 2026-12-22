#pragma once

#include "MomentDesc.h"

#include "Playmetry/PurchaseDesc.h"

#include "Playmetry/Config/Vector.h"

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    // A purchase made before the store told the price of the product.
    struct HeldPurchaseDesc
    {
        MomentDesc moment;
        PurchaseDesc purchase;
    };
    //////////////////////////////////////////////////////////////////////////
    typedef Vector<HeldPurchaseDesc> VectorHeldPurchases;
    //////////////////////////////////////////////////////////////////////////
}

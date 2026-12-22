#pragma once

#include "HeldPurchaseDesc.h"

#include "Playmetry/ProductDesc.h"
#include "Playmetry/PurchaseDesc.h"

#include "Playmetry/Config/StringView.h"
#include "Playmetry/Config/Vector.h"

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    typedef Vector<ProductDesc> VectorProducts;
    typedef Vector<PurchaseDesc> VectorPurchases;
    //////////////////////////////////////////////////////////////////////////
    // Brings together what a store tells apart: the prices of the products
    // and the purchases, which name a product and not what was paid for it.
    class PurchaseKeeper
    {
    public:
        PurchaseKeeper();
        ~PurchaseKeeper();

    public:
        // Refused without an id, a currency or a sensible price.
        bool setProduct( const ProductDesc & _product );
        bool findProduct( StringView _productId, ProductDesc * const _product ) const;

    public:
        // False when this purchase was already told about since the start:
        // stores repeat a transaction until the game confirms it.
        bool registerPurchase( const PurchaseDesc & _purchase );

    public:
        void holdPurchase( const HeldPurchaseDesc & _held );

        // Hands over one held purchase of a product whose price is known.
        bool popPricedPurchase( HeldPurchaseDesc * const _held, ProductDesc * const _product );

        VectorHeldPurchases & getHeldPurchases();
        const VectorHeldPurchases & getHeldPurchases() const;

        void clearHeldPurchases();

    protected:
        VectorProducts m_products;
        VectorPurchases m_registered;
        VectorHeldPurchases m_held;
    };
    //////////////////////////////////////////////////////////////////////////
}

#include "PurchaseKeeper.h"

#include <cmath>

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    // A product that has left the store never gets a price, and its purchase
    // would be kept forever.
    const size_t HELD_PURCHASES_MAX = 64;
    //////////////////////////////////////////////////////////////////////////
    namespace Detail
    {
        //////////////////////////////////////////////////////////////////////////
        static bool isSamePurchase( const PurchaseDesc & _left, const PurchaseDesc & _right )
        {
            if( _left.transactionId != _right.transactionId )
            {
                return false;
            }

            if( _left.productId != _right.productId )
            {
                return false;
            }

            return true;
        }
        //////////////////////////////////////////////////////////////////////////
    }
    //////////////////////////////////////////////////////////////////////////
    PurchaseKeeper::PurchaseKeeper()
    {
    }
    //////////////////////////////////////////////////////////////////////////
    PurchaseKeeper::~PurchaseKeeper()
    {
    }
    //////////////////////////////////////////////////////////////////////////
    bool PurchaseKeeper::setProduct( const ProductDesc & _product )
    {
        if( _product.id.empty() == true )
        {
            return false;
        }

        if( _product.currency.empty() == true )
        {
            return false;
        }

        if( std::isfinite( _product.price ) == false || _product.price < 0.0 )
        {
            return false;
        }

        for( ProductDesc & product : m_products )
        {
            if( product.id != _product.id )
            {
                continue;
            }

            product = _product;

            return true;
        }

        m_products.push_back( _product );

        return true;
    }
    //////////////////////////////////////////////////////////////////////////
    bool PurchaseKeeper::findProduct( StringView _productId, ProductDesc * const _product ) const
    {
        for( const ProductDesc & product : m_products )
        {
            if( product.id != _productId )
            {
                continue;
            }

            *_product = product;

            return true;
        }

        return false;
    }
    //////////////////////////////////////////////////////////////////////////
    bool PurchaseKeeper::registerPurchase( const PurchaseDesc & _purchase )
    {
        for( const PurchaseDesc & registered : m_registered )
        {
            if( Detail::isSamePurchase( registered, _purchase ) == true )
            {
                return false;
            }
        }

        m_registered.push_back( _purchase );

        return true;
    }
    //////////////////////////////////////////////////////////////////////////
    void PurchaseKeeper::holdPurchase( const HeldPurchaseDesc & _held )
    {
        if( m_held.size() == HELD_PURCHASES_MAX )
        {
            m_held.erase( m_held.begin() );
        }

        m_held.push_back( _held );
    }
    //////////////////////////////////////////////////////////////////////////
    bool PurchaseKeeper::popPricedPurchase( HeldPurchaseDesc * const _held, ProductDesc * const _product )
    {
        for( VectorHeldPurchases::iterator it = m_held.begin(), it_end = m_held.end(); it != it_end; ++it )
        {
            const HeldPurchaseDesc & held = *it;

            if( this->findProduct( held.purchase.productId, _product ) == false )
            {
                continue;
            }

            *_held = held;

            m_held.erase( it );

            return true;
        }

        return false;
    }
    //////////////////////////////////////////////////////////////////////////
    VectorHeldPurchases & PurchaseKeeper::getHeldPurchases()
    {
        return m_held;
    }
    //////////////////////////////////////////////////////////////////////////
    const VectorHeldPurchases & PurchaseKeeper::getHeldPurchases() const
    {
        return m_held;
    }
    //////////////////////////////////////////////////////////////////////////
    void PurchaseKeeper::clearHeldPurchases()
    {
        m_held.clear();
    }
    //////////////////////////////////////////////////////////////////////////
}

#pragma once

#include "Playmetry/AdRevenueDesc.h"
#include "Playmetry/ClientDesc.h"
#include "Playmetry/ParameterDesc.h"
#include "Playmetry/ProductDesc.h"
#include "Playmetry/PurchaseDesc.h"
#include "Playmetry/StatisticsDesc.h"
#include "Playmetry/Transport.h"

#include "Playmetry/Config/SharedPtr.h"
#include "Playmetry/Config/String.h"
#include "Playmetry/Config/StringView.h"
#include "Playmetry/Config/Timestamp.h"

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    typedef SharedPtr<class ClientCore> ClientCorePtr;
    //////////////////////////////////////////////////////////////////////////
    // The client owns what is easy to get wrong and identical in every
    // engine: event ids, numbering, batching, the retry rules and the unsent
    // queue. The host supplies what differs: how to make an HTTP POST, and
    // where to keep a small text between launches.
    //
    // Every method may be called from any thread.
    class Client
    {
    public:
        Client( const ClientDesc & _desc, const LambdaSend & _send );
        Client( const ClientDesc & _desc, const LambdaSend & _send, const LambdaClock & _systemClock, const LambdaClock & _monotonicClock );
        ~Client();

    public:
        // Both apply to the events tracked from now on.
        // Notify on gaining/losing focus if the plan includes pm_focus and
        // pm_blur. Duplicate notifications are harmless.
        void setActive( bool _active );

        void setSessionId( StringView _sessionId );
        void getSessionId( String * const _sessionId ) const;
        void setUserId( StringView _userId );
        // JSON object of effective RC splits. Empty clears the snapshot.
        void setConfigSplitIds( StringView _json );

    public:
        // The id the events travel under: a support screen should show it,
        // and it is what the server needs to delete a player's data. It
        // differs from ClientDesc::installId when the server knew that id
        // as somebody else's.
        void getInstallId( String * const _installId ) const;

        void getStatistics( StatisticsDesc * const _statistics ) const;

    public:
        // Queues one event. A timestamp is needed only for an event that
        // happened earlier; it is in the date of the device, and 0 means now.
        void track( StringView _name );
        void track( StringView _name, const VectorParameters & _parameters );
        void track( StringView _name, const VectorParameters & _parameters, Timestamp _timestamp );

    public:
        // Money goes in two events of fixed names and parameters: `purchase`
        // with amount, currency, product_id, transaction_id and quantity,
        // and `ad_revenue` with amount, currency, network and format. The
        // tracking plan must have them.

        // The price of a product as the store tells it. A price that arrives
        // after the purchase releases that purchase.
        void setProduct( const ProductDesc & _product );

        // A paid transaction. False means that nothing was taken: it has no
        // number or no product, or it was already told about.
        //
        // The event waits until the price of the product is known, keeps the
        // moment of the purchase and survives a restart meanwhile. It goes
        // with the next tick() and not with the next full batch.
        bool trackPurchase( const PurchaseDesc & _purchase );

        // One shown ad that brought money.
        void trackAdRevenue( const AdRevenueDesc & _revenue );

    public:
        // Without the player's consent nothing is collected: what was not
        // sent yet is thrown away and track() does nothing. Consent is
        // taken as given until this says otherwise.
        void setConsent( bool _consent );

    public:
        // Sends a batch when one is due. Call it about once a second.
        void tick();

        // Sends what waits without waiting for a full batch: on pause, on
        // exit, after a purchase.
        void flush();

    public:
        // The unsent events, the event counter and the install token as text.
        // Keep it between launches and hand it to restore() before the first
        // track(): without it the events queued at exit are lost, and the
        // server's estimate of lost events becomes too optimistic.
        //
        // A mobile system ends a game without a warning, so save about once a
        // second whenever hasUnsavedChanges() says so.
        bool hasUnsavedChanges() const;
        void save( String * const _state );

        // Text that save() did not produce is refused and changes nothing: a
        // damaged file must never stop the game.
        bool restore( StringView _state );

    protected:
        ClientCorePtr m_core;
    };
    //////////////////////////////////////////////////////////////////////////
}

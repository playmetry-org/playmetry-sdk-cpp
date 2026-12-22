#pragma once

#include "Playmetry/AdRevenueDesc.h"
#include "Playmetry/ClientDesc.h"
#include "Playmetry/ParameterDesc.h"
#include "Playmetry/ProductDesc.h"
#include "Playmetry/PurchaseDesc.h"
#include "Playmetry/StatisticsDesc.h"
#include "Playmetry/Transport.h"

#include "EventDesc.h"
#include "HeldPurchaseDesc.h"
#include "MomentDesc.h"
#include "PurchaseKeeper.h"
#include "Randomizer.h"

#include "Playmetry/Config/Mutex.h"
#include "Playmetry/Config/SharedPtr.h"
#include "Playmetry/Config/String.h"
#include "Playmetry/Config/StringView.h"
#include "Playmetry/Config/Timestamp.h"

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    // The state behind Client. It is shared, so that an answer of the host
    // that arrives after the client is gone finds nothing instead of a
    // dangling pointer.
    class ClientCore
        : public SharedFromThis<ClientCore>
    {
    public:
        ClientCore( const ClientDesc & _desc, const LambdaSend & _send, const LambdaClock & _systemClock, const LambdaClock & _monotonicClock );
        ~ClientCore();

    public:
        // Notify on gaining/losing focus if the plan includes pm_focus and
        // pm_blur. Duplicate notifications are harmless.
        void setActive( bool _active );

        void setSessionId( StringView _sessionId );
        void getSessionId( String * const _sessionId ) const;
        void setUserId( StringView _userId );
        // JSON object of effective RC splits. Empty clears the snapshot.
        void setConfigSplitIds( StringView _json );

    public:
        void getInstallId( String * const _installId ) const;
        void getStatistics( StatisticsDesc * const _statistics ) const;

    public:
        void track( StringView _name, const VectorParameters & _parameters, Timestamp _timestamp );
        void process( bool _flush );

    public:
        void setProduct( const ProductDesc & _product );
        bool trackPurchase( const PurchaseDesc & _purchase );
        void trackAdRevenue( const AdRevenueDesc & _revenue );

    public:
        void setConsent( bool _consent );

    public:
        bool hasUnsavedChanges() const;
        void save( String * const _state );
        bool restore( StringView _state );

    protected:
        // These two take the mutex. The methods below them expect it taken.
        bool prepareRequest_( bool _flush, RequestDesc * const _request, bool * const _registration, uint64_t * const _requestId );
        bool completeResponse_( bool _registration, uint64_t _requestId, const ResponseDesc & _response );

        // Calls the host, so it must not hold the mutex.
        void completeRequest_( bool _registration, uint64_t _requestId, const ResponseDesc & _response );

    protected:
        void addEvent_( StringView _name, const VectorParameters & _parameters, const MomentDesc & _moment, Timestamp _monotonic );
        void addPurchase_( const HeldPurchaseDesc & _held, const ProductDesc & _product, Timestamp _monotonic );
        void addPricedPurchases_( Timestamp _monotonic );

    protected:
        const String & getInstallId_() const;

    protected:
        Timestamp getTimestamp_( EClockType _clock, Timestamp _monotonic ) const;
        Timestamp getEventTimestamp_( Timestamp _hostTimestamp, Timestamp _monotonic ) const;

    protected:
        void synchronizeClock_( const ResponseDesc & _response, Timestamp _monotonic );
        void moveToServerClock_( MomentDesc * const _moment, int64_t _shift, Timestamp _now ) const;
        void moveEventToServerClock_( EventDesc * const _event, int64_t _shift, Timestamp _now ) const;

    protected:
        void restoreEvents_( VectorEvents & _events, Timestamp _monotonic );
        void restorePurchases_( VectorHeldPurchases & _purchases, Timestamp _monotonic );
        void restoreInstall_( StringView _installId, StringView _hostInstallId, StringView _installToken );
        void replaceInstallId_();

    protected:
        bool isRequestInTheAir_() const;
        bool abandonRequest_( Timestamp _monotonic );
        bool isBatchDue_( Timestamp _monotonic ) const;
        bool isRegistrationRequired_() const;
        bool isInstallTokenRejected_( int32_t _status ) const;

    protected:
        void makeRegistrationRequest_( RequestDesc * const _request );
        void makeBatchRequest_( Timestamp _monotonic, RequestDesc * const _request );

    protected:
        bool completeRegistration_( const ResponseDesc & _response, Timestamp _monotonic );
        bool completeBatch_( const ResponseDesc & _response, Timestamp _monotonic );

    protected:
        void countAcceptedEvents_( size_t _count, const ResponseDesc & _response );
        void removeSentEvents_( size_t _count, Timestamp _monotonic );
        void scheduleRetry_( const ResponseDesc & _response, Timestamp _monotonic );
        void trimQueue_();

    protected:
        mutable Mutex m_mutex;

        ClientDesc m_desc;
        String m_configSplitIds;
        LambdaSend m_send;
        LambdaClock m_systemClock;
        LambdaClock m_monotonicClock;

        // The clock new events are stamped with: the device's date until the
        // first answer brings the server's time. Either is the monotonic
        // counter plus an offset.
        EClockType m_clock;
        int64_t m_deviceOffset;
        int64_t m_serverOffset;

        Randomizer m_randomizer;

        // The oldest first.
        DequeEvents m_queue;

        PurchaseKeeper m_purchaseKeeper;

        // How many events at the front belong to the request in the air.
        size_t m_sentCount;

        // The number of the last event of this installation.
        uint64_t m_sequence;

        // Tells the answer the client waits for from the one it gave up on.
        uint64_t m_requestId;

        // All moments here are counted by the monotonic clock.
        Timestamp m_requestBegin;
        Timestamp m_waitingSince;
        Timestamp m_nextAttempt;
        uint64_t m_backoff;
        bool m_flushRequested;

        // The player agreed to be counted.
        void updateActivity_();
        bool m_active = false;
        bool m_measuring = false;
        bool m_hadActivity = false;
        Timestamp m_lastTransition = 0;
        bool m_consent;

        // Something happened that the last save does not know.
        bool m_changed;

        StatisticsDesc m_statistics;

        // The id used instead of the host's one, when that turned out to
        // belong to another copy of the game. Usually empty.
        String m_installId;

        // The token the server issued to this install. It may be stale.
        String m_installToken;

        // False: register before the next batch.
        bool m_installTokenUsable;

        // Issued, and not yet accepted with a batch.
        bool m_installTokenFresh;

        // A registration is in the air.
        bool m_registering;

        // The server issues no install tokens, events go under the build token.
        bool m_buildTokenFallback;
    };
    //////////////////////////////////////////////////////////////////////////
    typedef SharedPtr<ClientCore> ClientCorePtr;
    typedef WeakPtr<ClientCore> ClientCoreWeakPtr;
    //////////////////////////////////////////////////////////////////////////
}

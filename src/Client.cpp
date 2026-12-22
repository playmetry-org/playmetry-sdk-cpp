#include "Playmetry/Client.h"

#include "ClientCore.h"
#include "ClockHelper.h"

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    Client::Client( const ClientDesc & _desc, const LambdaSend & _send )
        : Client( _desc, _send, &Helper::getSystemTimestamp, &Helper::getMonotonicTimestamp )
    {
    }
    //////////////////////////////////////////////////////////////////////////
    Client::Client( const ClientDesc & _desc, const LambdaSend & _send, const LambdaClock & _systemClock, const LambdaClock & _monotonicClock )
        : m_core( Helper::makeShared<ClientCore>( _desc, _send, _systemClock, _monotonicClock ) )
    {
    }
    //////////////////////////////////////////////////////////////////////////
    Client::~Client()
    {
    }
    //////////////////////////////////////////////////////////////////////////
    void Client::setActive( bool _active )
    {
        m_core->setActive( _active );
    }
    //////////////////////////////////////////////////////////////////////////
    void Client::setSessionId( StringView _sessionId )
    {
        m_core->setSessionId( _sessionId );
    }
    //////////////////////////////////////////////////////////////////////////
    void Client::getSessionId( String * const _sessionId ) const
    {
        m_core->getSessionId( _sessionId );
    }
    //////////////////////////////////////////////////////////////////////////
    void Client::setConfigSplitIds( StringView _json )
    {
        m_core->setConfigSplitIds( _json );
    }
    //////////////////////////////////////////////////////////////////////////
    void Client::setUserId( StringView _userId )
    {
        m_core->setUserId( _userId );
    }
    //////////////////////////////////////////////////////////////////////////
    void Client::getInstallId( String * const _installId ) const
    {
        m_core->getInstallId( _installId );
    }
    //////////////////////////////////////////////////////////////////////////
    void Client::getStatistics( StatisticsDesc * const _statistics ) const
    {
        m_core->getStatistics( _statistics );
    }
    //////////////////////////////////////////////////////////////////////////
    void Client::track( StringView _name )
    {
        VectorParameters parameters;

        m_core->track( _name, parameters, 0 );
    }
    //////////////////////////////////////////////////////////////////////////
    void Client::track( StringView _name, const VectorParameters & _parameters )
    {
        m_core->track( _name, _parameters, 0 );
    }
    //////////////////////////////////////////////////////////////////////////
    void Client::track( StringView _name, const VectorParameters & _parameters, Timestamp _timestamp )
    {
        m_core->track( _name, _parameters, _timestamp );
    }
    //////////////////////////////////////////////////////////////////////////
    void Client::setProduct( const ProductDesc & _product )
    {
        m_core->setProduct( _product );
    }
    //////////////////////////////////////////////////////////////////////////
    bool Client::trackPurchase( const PurchaseDesc & _purchase )
    {
        if( m_core->trackPurchase( _purchase ) == false )
        {
            return false;
        }

        return true;
    }
    //////////////////////////////////////////////////////////////////////////
    void Client::trackAdRevenue( const AdRevenueDesc & _revenue )
    {
        m_core->trackAdRevenue( _revenue );
    }
    //////////////////////////////////////////////////////////////////////////
    void Client::setConsent( bool _consent )
    {
        m_core->setConsent( _consent );
    }
    //////////////////////////////////////////////////////////////////////////
    void Client::tick()
    {
        m_core->process( false );
    }
    //////////////////////////////////////////////////////////////////////////
    void Client::flush()
    {
        m_core->process( true );
    }
    //////////////////////////////////////////////////////////////////////////
    bool Client::hasUnsavedChanges() const
    {
        bool changed = m_core->hasUnsavedChanges();

        return changed;
    }
    //////////////////////////////////////////////////////////////////////////
    void Client::save( String * const _state )
    {
        m_core->save( _state );
    }
    //////////////////////////////////////////////////////////////////////////
    bool Client::restore( StringView _state )
    {
        if( m_core->restore( _state ) == false )
        {
            return false;
        }

        return true;
    }
    //////////////////////////////////////////////////////////////////////////
}

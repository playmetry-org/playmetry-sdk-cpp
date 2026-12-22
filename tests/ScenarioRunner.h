#pragma once

#include "TestHost.h"

#include "Playmetry/Client.h"

#include "Playmetry/Config/SharedPtr.h"
#include "Playmetry/Config/String.h"
#include "Playmetry/Config/Vector.h"

namespace Playmetry
{
    //////////////////////////////////////////////////////////////////////////
    typedef SharedPtr<Client> ClientPtr;
    typedef Vector<String> VectorStrings;
    //////////////////////////////////////////////////////////////////////////
    // Performs one file of playmetry-sdk-scenarios, the description of
    // behaviour that the clients of all languages share. Its README has the
    // commands.
    class ScenarioRunner
    {
    public:
        explicit ScenarioRunner( const String & _name );
        ~ScenarioRunner();

    public:
        // The number of the lines that did not come true.
        uint32_t run( const String & _text );

    protected:
        bool perform_( const String & _line );
        bool performExpectation_( const String & _what, const String & _rest );

    protected:
        const ClientPtr & getClient_();

        // Hands over what the closed client left, for the new one to restore.
        void restart_( uint64_t _milliseconds, String * const _state );

        void answerRequest_( const RequestDesc & _request, ResponseDesc * const _response ) const;

    protected:
        bool trackEvent_( const VectorStrings & _words, size_t _first, Timestamp _timestamp );
        bool setOption_( const String & _name, uint64_t _value );
        bool checkTimestamp_( const VectorStrings & _words ) const;
        bool checkRepeat_() const;
        bool checkStatistics_( const String & _name, uint64_t _value ) const;
        bool checkInstall_( const String & _what ) const;

    protected:
        String m_name;

        TestHost m_host;
        ClientDesc m_desc;
        ClientPtr m_client;

        ResponseDesc m_ingestAnswer;
        ResponseDesc m_registerAnswer;

        String m_rememberedInstallId;
    };
    //////////////////////////////////////////////////////////////////////////
}

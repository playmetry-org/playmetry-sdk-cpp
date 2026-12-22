#pragma once

#include "Playmetry/Config/String.h"
#include "Playmetry/Config/Version.h"

namespace Playmetry
{
    struct ClientDesc
    {
        // The full address of POST /v1/ingest.
        String url;

        // The full address of POST /v1/register. Empty when installs do not
        // register and events travel under the build token.
        String registerUrl;

        // The build token. Empty when the server asks for none.
        String token;

        // Must match the project of the server.
        String project;
        String environment = "prod";

        // Required. Stable for the installation, and random: whoever can
        // guess it can ask the server about it.
        String installId;

        // Required. New for every launch.
        String sessionId;

        String userId;
        String platform;
        String osVersion;
        String deviceModel;
        String locale;
        String appVersion;
        String build;

        // The id of the tracking plan the build was made with, as printed by
        // `playmetry plan lint`.
        String plan;

        String sdk = PLAYMETRY_SDK_NAME;

        // A batch goes as soon as this many events wait...
        size_t batchEvents = 40;

        // ...or when the oldest of them has waited this long.
        uint64_t flushIntervalMilliseconds = 30000;

        size_t maxBatchEvents = 500;
        size_t maxBatchBytes = 524288;

        // Beyond this the oldest events are dropped.
        size_t maxQueueEvents = 5000;

        uint64_t retryMinMilliseconds = 2000;
        uint64_t retryMaxMilliseconds = 300000;

        // After this long without an answer the client stops waiting for it.
        // It must be longer than the timeout of the host's own HTTP stack.
        uint64_t responseTimeoutMilliseconds = 90000;

        // Turn off only to make tests exact.
        bool retryJitter = true;

        // Mark automatic focus events only when a crash source is connected.
        bool crashMonitor = false;
    };
}

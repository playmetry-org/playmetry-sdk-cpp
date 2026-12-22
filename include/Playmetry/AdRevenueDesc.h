#pragma once

#include "Playmetry/Config/String.h"

namespace Playmetry
{
    // What one shown ad brought, as the ad mediation tells it.
    struct AdRevenueDesc
    {
        // In whole units of the currency. Usually a small fraction of one.
        double amount = 0.0;

        // Three capital letters of ISO 4217.
        String currency = "USD";

        // Who paid: AppLovin, AdMob Network, Unity Ads.
        String network;

        // rewarded, interstitial, banner.
        String format;

        // The rest is optional, and an empty text is not sent. The tracking
        // plan must list what is sent: placement, ad_unit, mediation and
        // precision.
        String placement;
        String adUnit;
        String mediation;
        String precision;
    };
}

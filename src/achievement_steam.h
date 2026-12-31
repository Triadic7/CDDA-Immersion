#pragma once
#ifndef CATA_SRC_ACHIEVEMENT_STEAM_H
#define CATA_SRC_ACHIEVEMENT_STEAM_H

#include "event_subscriber.h"

// Keep the event subscriber interface without requiring the Steam SDK.
class CSteamAchievements : public event_subscriber
{
    public:
        void notify( const cata::event & ) override {}
};

CSteamAchievements &get_steam_achievements();

#endif

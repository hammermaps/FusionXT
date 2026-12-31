/*
weather_exposure.h - damage for staying too long in cold or in a sandstorm
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/
#pragma once

class CBasePlayer;
class CBaseEntity;

// what a weather does to a player who stays in it, keys "damage" and "exposure"
struct weather_harm_t
{
	float	damage = 0.0f;		// every two seconds, 0 = harmless
	float	exposure = 30.0f;	// seconds before the first damage
};

// false if nothing at the place of the player is harmful
bool Weather_ColdAt( CBasePlayer *pPlayer, weather_harm_t &harm, bool &needsSky );
bool SkyWeather_SandstormHarm( weather_harm_t &harm );
// the dust of a sandstorm is too thick for the looker to make out the target
bool SkyWeather_HidesFrom( CBaseEntity *looker, CBaseEntity *target, bool alert );
void Weather_UpdateExposure( CBasePlayer *pPlayer );

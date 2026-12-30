/*
weather_exposure.cpp - damage for staying too long in cold or in a sandstorm
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later

Off unless a weather entity has the key "damage". A roof protects, only a brush
volume of rain or snow is cold wherever it is, so that it can be a freezer.
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "weather_exposure.h"
#include "hud_notice.h"

namespace
{
	constexpr float CHECK_TIME = 1.0f;
	constexpr float RECOVERY = 3.0f;	// times faster than the harm builds up

	bool UnderSky( CBasePlayer *pPlayer )
	{
		TraceResult tr;
		const Vector start = pPlayer->EyePosition();
		UTIL_TraceLine( start, start + Vector( 0, 0, 16384 ), ignore_monsters, pPlayer->edict(), &tr );
		return UTIL_PointContents( tr.vecEndPos ) == CONTENTS_SKY;
	}

	// the time spent is counted from 0 to the exposure, every second damage follows at each other check
	void Apply( CBasePlayer *pPlayer, float &time, bool harmed, const weather_harm_t &harm, int damageType,
		const char *warning, const char *pain )
	{
		if( !harmed )
		{
			time = Q_max( time - CHECK_TIME * RECOVERY, 0.0f );
			return;
		}

		const float before = time;
		time += CHECK_TIME;
		if( before < harm.exposure * 0.5f && time >= harm.exposure * 0.5f )
			UTIL_HudNotice( pPlayer, notice_t::Warning, "Weather", warning );
		if( time < harm.exposure )
			return;
		if( before < harm.exposure )
			UTIL_HudNotice( pPlayer, notice_t::Danger, "Weather", pain );
		// every other check
		if( time < harm.exposure + CHECK_TIME * 2.0f )
			return;
		time = harm.exposure;
		entvars_t *world = VARS( INDEXENT( 0 ));
		pPlayer->TakeDamage( world, world, harm.damage, damageType );
		ALERT( at_aiconsole, "weather harm: %s, %.0f, health %.0f\n", pain, harm.damage, pPlayer->pev->health );
	}
}

void Weather_UpdateExposure( CBasePlayer *pPlayer )
{
	if( gpGlobals->time < pPlayer->m_flNextExposureCheck && pPlayer->m_flNextExposureCheck - gpGlobals->time <= CHECK_TIME )
		return;
	pPlayer->m_flNextExposureCheck = gpGlobals->time + CHECK_TIME;
	if( !pPlayer->IsAlive() || pPlayer->pev->iuser1 )
		return;

	weather_harm_t cold, sand;
	bool needsSky = true;
	const bool inCold = Weather_ColdAt( pPlayer, cold, needsSky );
	const bool inSand = SkyWeather_SandstormHarm( sand );
	const bool outside = (( inCold && needsSky ) || inSand ) && UnderSky( pPlayer );

	Apply( pPlayer, pPlayer->m_flColdExposure, inCold && ( outside || !needsSky ), cold, DMG_FREEZE,
		"You are getting cold", "You are freezing" );
	Apply( pPlayer, pPlayer->m_flSandExposure, inSand && outside, sand, DMG_GENERIC,
		"The dust makes it hard to breathe", "You are choking" );
}

/*
env_skyweather.cpp - heat lightning, rainbow and sandstorm wall, see client/render/gl_sky_weather.cpp
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "user_messages.h"
#include "weather_exposure.h"

extern DLL_GLOBAL BOOL g_fGameOver;

#define SF_SKYWEATHER_ACTIVE	1

// The newest entity that is on decides.
class CEnvSkyWeather : public CPointEntity
{
	DECLARE_CLASS( CEnvSkyWeather, CPointEntity );
public:
	void Precache( void );
	void Spawn( void );
	void KeyValue( KeyValueData *pkvd );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void UpdateOnRemove( void );
	void SendInitialState( CBaseEntity *pPlayer );
	STATE GetState( void ) { return IsActive() ? STATE_ON : STATE_OFF; }

	bool GetSandstormHarm( weather_harm_t &harm ) const;
	float SightRange( void ) const;
	static CEnvSkyWeather *Newest( void );

	DECLARE_DATADESC();

private:
	bool IsActive( void ) const { return FBitSet( pev->spawnflags, SF_SKYWEATHER_ACTIVE ) != 0; }
	static void Send( CBaseEntity *pPlayer, float fadeTime );

	float	m_flFlashes = 0.0f, m_flRumble = 0.5f;
	float	m_flRainbow = 0.0f, m_flSandstorm = 0.0f;
	float	m_flVisibility = 500.0f;
	float	m_flFadeTime = 20.0f;
	float	m_flActivated = 0.0f;
	float	m_flHarmDamage = 0.0f, m_flHarmExposure = 0.0f;
};

LINK_ENTITY_TO_CLASS( env_skyweather, CEnvSkyWeather );

BEGIN_DATADESC( CEnvSkyWeather )
	DEFINE_KEYFIELD( m_flFlashes, FIELD_FLOAT, "flashes" ),
	DEFINE_KEYFIELD( m_flRumble, FIELD_FLOAT, "rumble" ),
	DEFINE_KEYFIELD( m_flRainbow, FIELD_FLOAT, "rainbow" ),
	DEFINE_KEYFIELD( m_flSandstorm, FIELD_FLOAT, "sandstorm" ),
	DEFINE_KEYFIELD( m_flVisibility, FIELD_FLOAT, "visibility" ),
	DEFINE_KEYFIELD( m_flHarmDamage, FIELD_FLOAT, "damage" ),
	DEFINE_KEYFIELD( m_flHarmExposure, FIELD_FLOAT, "exposure" ),
	DEFINE_KEYFIELD( m_flFadeTime, FIELD_FLOAT, "fadetime" ),
	DEFINE_FIELD( m_flActivated, FIELD_TIME ),
END_DATADESC()

void CEnvSkyWeather::KeyValue( KeyValueData *pkvd )
{
	const float value = Q_atof( KeyNumber( pkvd ));
	pkvd->fHandled = TRUE;

	if( FStrEq( pkvd->szKeyName, "flashes" ))
		m_flFlashes = bound( 0.0f, value, 60.0f );
	else if( FStrEq( pkvd->szKeyName, "rumble" ))
		m_flRumble = bound( 0.0f, value, 1.0f );
	else if( FStrEq( pkvd->szKeyName, "rainbow" ))
		m_flRainbow = bound( 0.0f, value, 1.0f );
	else if( FStrEq( pkvd->szKeyName, "sandstorm" ))
		m_flSandstorm = bound( 0.0f, value, 1.0f );
	else if( FStrEq( pkvd->szKeyName, "visibility" ))
		m_flVisibility = bound( 0.0f, value, 30000.0f );
	else if( FStrEq( pkvd->szKeyName, "damage" ))
		m_flHarmDamage = Q_max( value, 0.0f );
	else if( FStrEq( pkvd->szKeyName, "exposure" ))
		m_flHarmExposure = Q_max( value, 0.0f );
	else if( FStrEq( pkvd->szKeyName, "fadetime" ))
		m_flFadeTime = Q_max( value, 0.0f );
	else
	{
		pkvd->fHandled = FALSE;
		BaseClass::KeyValue( pkvd );
	}
}

void CEnvSkyWeather::Precache( void )
{
	PRECACHE_SOUND( "weather/thunder_far.wav" );
}

void CEnvSkyWeather::Spawn( void )
{
	Precache();
	pev->solid = SOLID_NOT;
	pev->effects |= EF_NODRAW;

	if( FStringNull( pev->targetname ))
	{
		SetBits( pev->spawnflags, SF_SKYWEATHER_ACTIVE );
		m_flActivated = gpGlobals->time;	// the one made last decides
	}
}

void CEnvSkyWeather::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if( !ShouldToggle( useType, IsActive( )))
		return;

	pev->spawnflags ^= SF_SKYWEATHER_ACTIVE;
	m_flActivated = gpGlobals->time;
	Send( NULL, m_flFadeTime );
}

void CEnvSkyWeather::UpdateOnRemove( void )
{
	if( IsActive() && !g_fGameOver )
	{
		ClearBits( pev->spawnflags, SF_SKYWEATHER_ACTIVE );
		Send( NULL, m_flFadeTime );
	}
	BaseClass::UpdateOnRemove();
}

void CEnvSkyWeather::SendInitialState( CBaseEntity *pPlayer )
{
	if( IsActive( ))
		Send( pPlayer, 0.0f );
}

CEnvSkyWeather *CEnvSkyWeather::Newest( void )
{
	CEnvSkyWeather *pNewest = NULL;
	CBaseEntity *pEntity = NULL;
	while(( pEntity = UTIL_FindEntityByClassname( pEntity, "env_skyweather" )) != NULL )
	{
		CEnvSkyWeather *pWeather = (CEnvSkyWeather *)pEntity;
		if( pWeather->IsActive() && ( !pNewest || pWeather->m_flActivated > pNewest->m_flActivated ))
			pNewest = pWeather;
	}

	return pNewest;
}

void CEnvSkyWeather::Send( CBaseEntity *pPlayer, float fadeTime )
{
	CEnvSkyWeather *pNewest = Newest();

	MESSAGE_BEGIN( pPlayer ? MSG_ONE : MSG_ALL, gmsgSkyWeather, NULL, pPlayer ? pPlayer->edict() : NULL );
		WRITE_BYTE( pNewest != NULL );
		if( pNewest )
		{
			WRITE_SHORT( pNewest->m_flFlashes * 100.0f );
			WRITE_BYTE( pNewest->m_flRumble * 255.0f );
			WRITE_BYTE( pNewest->m_flRainbow * 255.0f );
			WRITE_BYTE( pNewest->m_flSandstorm * 255.0f );
			WRITE_SHORT( pNewest->pev->angles.y );
			WRITE_SHORT( pNewest->m_flVisibility );
		}
		WRITE_SHORT( bound( 0.0f, fadeTime * 10.0f, 32767.0f ));
	MESSAGE_END();
}

bool CEnvSkyWeather::GetSandstormHarm( weather_harm_t &harm ) const
{
	// one without sight stays on the horizon and reaches nobody
	if( m_flHarmDamage <= 0.0f || m_flSandstorm <= 0.0f || m_flVisibility <= 0.0f )
		return false;
	harm.damage = m_flHarmDamage;
	if( m_flHarmExposure > 0.0f )
		harm.exposure = m_flHarmExposure;
	return true;
}

bool SkyWeather_SandstormHarm( weather_harm_t &harm )
{
	const CEnvSkyWeather *pWeather = CEnvSkyWeather::Newest();
	return pWeather && pWeather->GetSandstormHarm( harm );
}

// as far as the fog of the client lets the player see, see R_SandstormFog
float CEnvSkyWeather::SightRange( void ) const
{
	constexpr float CLEAR_SIGHT = 2048.0f;
	if( m_flSandstorm <= 0.0f || m_flVisibility <= 0.0f )
		return 0.0f;

	// first the wall comes up on the horizon, then it arrives
	const float fade = m_flFadeTime > 0.0f ? ( gpGlobals->time - m_flActivated ) / m_flFadeTime : 1.0f;
	const float part = bound( 0.0f, ( fade - 0.3f ) / 0.7f, 1.0f );
	const float weight = part * part * ( 3.0f - 2.0f * part );
	if( weight <= 0.0f || m_flVisibility >= CLEAR_SIGHT )
		return 0.0f;
	return CLEAR_SIGHT + ( Q_max( m_flVisibility, 64.0f ) - CLEAR_SIGHT ) * weight;
}

static bool UnderOpenSky( CBaseEntity *pEntity )
{
	TraceResult tr;
	const Vector start = pEntity->EyePosition();
	UTIL_TraceLine( start, start + Vector( 0, 0, 16384 ), ignore_monsters, pEntity->edict(), &tr );
	return UTIL_PointContents( tr.vecEndPos ) == CONTENTS_SKY;
}

bool SkyWeather_HidesFrom( CBaseEntity *looker, CBaseEntity *target, bool alert )
{
	// every monster asks for each of its neighbours, search the storm once a frame
	static float checked = -1.0f, range = 0.0f;
	if( checked != gpGlobals->time )
	{
		checked = gpGlobals->time;
		const CEnvSkyWeather *pWeather = CEnvSkyWeather::Newest();
		range = pWeather ? pWeather->SightRange() : 0.0f;
	}

	// who is already on to the target does not lose it that easily
	if( range <= 0.0f || ( target->GetAbsOrigin() - looker->GetAbsOrigin( )).Length() <= range * ( alert ? 1.5f : 1.0f ))
		return false;
	// inside of a building there is no dust
	return UnderOpenSky( looker ) || UnderOpenSky( target );
}

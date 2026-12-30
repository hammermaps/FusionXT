/*
env_skyweather.cpp - heat lightning, rainbow and sandstorm wall, see client/render/gl_sky_weather.cpp
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "user_messages.h"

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

	DECLARE_DATADESC();

private:
	bool IsActive( void ) const { return FBitSet( pev->spawnflags, SF_SKYWEATHER_ACTIVE ) != 0; }
	static void Send( CBaseEntity *pPlayer, float fadeTime );

	float	m_flFlashes = 0.0f, m_flRumble = 0.5f;
	float	m_flRainbow = 0.0f, m_flSandstorm = 0.0f;
	float	m_flVisibility = 500.0f;
	float	m_flFadeTime = 20.0f;
	float	m_flActivated = 0.0f;
};

LINK_ENTITY_TO_CLASS( env_skyweather, CEnvSkyWeather );

BEGIN_DATADESC( CEnvSkyWeather )
	DEFINE_KEYFIELD( m_flFlashes, FIELD_FLOAT, "flashes" ),
	DEFINE_KEYFIELD( m_flRumble, FIELD_FLOAT, "rumble" ),
	DEFINE_KEYFIELD( m_flRainbow, FIELD_FLOAT, "rainbow" ),
	DEFINE_KEYFIELD( m_flSandstorm, FIELD_FLOAT, "sandstorm" ),
	DEFINE_KEYFIELD( m_flVisibility, FIELD_FLOAT, "visibility" ),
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
		SetBits( pev->spawnflags, SF_SKYWEATHER_ACTIVE );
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

void CEnvSkyWeather::Send( CBaseEntity *pPlayer, float fadeTime )
{
	CEnvSkyWeather *pNewest = NULL;
	CBaseEntity *pEntity = NULL;
	while(( pEntity = UTIL_FindEntityByClassname( pEntity, "env_skyweather" )) != NULL )
	{
		CEnvSkyWeather *pWeather = (CEnvSkyWeather *)pEntity;
		if( pWeather->IsActive() && ( !pNewest || pWeather->m_flActivated > pNewest->m_flActivated ))
			pNewest = pWeather;
	}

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

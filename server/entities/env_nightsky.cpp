/*
env_nightsky.cpp - stars, moon and shooting stars, see client/render/gl_sky_night.cpp
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "user_messages.h"

extern DLL_GLOBAL BOOL g_fGameOver;

#define SF_NIGHT_ACTIVE	1

// The newest entity that is on decides.
class CEnvNightSky : public CPointEntity
{
	DECLARE_CLASS( CEnvNightSky, CPointEntity );
public:
	void Spawn( void );
	void KeyValue( KeyValueData *pkvd );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void UpdateOnRemove( void );
	void SendInitialState( CBaseEntity *pPlayer );
	STATE GetState( void ) { return IsActive() ? STATE_ON : STATE_OFF; }

	DECLARE_DATADESC();

private:
	bool IsActive( void ) const { return FBitSet( pev->spawnflags, SF_NIGHT_ACTIVE ) != 0; }
	static void Send( CBaseEntity *pPlayer, float fadeTime );

	float	m_flStars = 1.0f, m_flMilkyWay = 0.7f, m_flRotation = 1.0f;
	float	m_flMeteors = 2.0f, m_flFireballs = 0.05f;
	float	m_flMoon = 1.0f, m_flMoonPitch = 30.0f, m_flMoonSize = 4.0f, m_flMoonPhase = 0.5f;
	float	m_flFadeTime = 10.0f;
	float	m_flActivated = 0.0f;
};

LINK_ENTITY_TO_CLASS( env_nightsky, CEnvNightSky );

BEGIN_DATADESC( CEnvNightSky )
	DEFINE_KEYFIELD( m_flStars, FIELD_FLOAT, "stars" ),
	DEFINE_KEYFIELD( m_flMilkyWay, FIELD_FLOAT, "milkyway" ),
	DEFINE_KEYFIELD( m_flRotation, FIELD_FLOAT, "rotation" ),
	DEFINE_KEYFIELD( m_flMeteors, FIELD_FLOAT, "meteors" ),
	DEFINE_KEYFIELD( m_flFireballs, FIELD_FLOAT, "fireballs" ),
	DEFINE_KEYFIELD( m_flMoon, FIELD_FLOAT, "moon" ),
	DEFINE_KEYFIELD( m_flMoonPitch, FIELD_FLOAT, "moonheight" ),
	DEFINE_KEYFIELD( m_flMoonSize, FIELD_FLOAT, "moonsize" ),
	DEFINE_KEYFIELD( m_flMoonPhase, FIELD_FLOAT, "moonphase" ),
	DEFINE_KEYFIELD( m_flFadeTime, FIELD_FLOAT, "fadetime" ),
	DEFINE_FIELD( m_flActivated, FIELD_TIME ),
END_DATADESC()

void CEnvNightSky::KeyValue( KeyValueData *pkvd )
{
	const float value = Q_atof( KeyNumber( pkvd ));
	pkvd->fHandled = TRUE;

	if( FStrEq( pkvd->szKeyName, "stars" ))
		m_flStars = bound( 0.0f, value, 1.0f );
	else if( FStrEq( pkvd->szKeyName, "milkyway" ))
		m_flMilkyWay = bound( 0.0f, value, 1.0f );
	else if( FStrEq( pkvd->szKeyName, "rotation" ))
		m_flRotation = bound( -360.0f, value, 360.0f );
	else if( FStrEq( pkvd->szKeyName, "meteors" ))
		m_flMeteors = bound( 0.0f, value, 120.0f );
	else if( FStrEq( pkvd->szKeyName, "fireballs" ))
		m_flFireballs = bound( 0.0f, value, 1.0f );
	else if( FStrEq( pkvd->szKeyName, "moon" ))
		m_flMoon = bound( 0.0f, value, 3.0f );
	else if( FStrEq( pkvd->szKeyName, "moonheight" ))
		m_flMoonPitch = bound( -10.0f, value, 90.0f );
	else if( FStrEq( pkvd->szKeyName, "moonsize" ))
		m_flMoonSize = bound( 0.2f, value, 30.0f );
	else if( FStrEq( pkvd->szKeyName, "moonphase" ))
		m_flMoonPhase = bound( 0.0f, value, 1.0f );
	else if( FStrEq( pkvd->szKeyName, "fadetime" ))
		m_flFadeTime = Q_max( value, 0.0f );
	else
	{
		pkvd->fHandled = FALSE;
		BaseClass::KeyValue( pkvd );
	}
}

void CEnvNightSky::Spawn( void )
{
	pev->solid = SOLID_NOT;
	pev->effects |= EF_NODRAW;

	if( FStringNull( pev->targetname ))
	{
		SetBits( pev->spawnflags, SF_NIGHT_ACTIVE );
		m_flActivated = gpGlobals->time;	// the one made last decides
	}
}

void CEnvNightSky::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if( !ShouldToggle( useType, IsActive( )))
		return;

	pev->spawnflags ^= SF_NIGHT_ACTIVE;
	m_flActivated = gpGlobals->time;
	Send( NULL, m_flFadeTime );
}

void CEnvNightSky::UpdateOnRemove( void )
{
	if( IsActive() && !g_fGameOver )
	{
		ClearBits( pev->spawnflags, SF_NIGHT_ACTIVE );
		Send( NULL, m_flFadeTime );
	}
	BaseClass::UpdateOnRemove();
}

void CEnvNightSky::SendInitialState( CBaseEntity *pPlayer )
{
	if( IsActive( ))
		Send( pPlayer, 0.0f );
}

void CEnvNightSky::Send( CBaseEntity *pPlayer, float fadeTime )
{
	CEnvNightSky *pNewest = NULL;
	CBaseEntity *pEntity = NULL;
	while(( pEntity = UTIL_FindEntityByClassname( pEntity, "env_nightsky" )) != NULL )
	{
		CEnvNightSky *pNight = (CEnvNightSky *)pEntity;
		if( pNight->IsActive() && ( !pNewest || pNight->m_flActivated > pNewest->m_flActivated ))
			pNewest = pNight;
	}

	MESSAGE_BEGIN( pPlayer ? MSG_ONE : MSG_ALL, gmsgNightSky, NULL, pPlayer ? pPlayer->edict() : NULL );
		WRITE_BYTE( pNewest != NULL );
		if( pNewest )
		{
			WRITE_BYTE( pNewest->m_flStars * 255.0f );
			WRITE_BYTE( pNewest->m_flMilkyWay * 255.0f );
			WRITE_SHORT( pNewest->m_flRotation * 90.0f );
			WRITE_SHORT( pNewest->m_flMeteors * 100.0f );
			WRITE_BYTE( pNewest->m_flFireballs * 255.0f );
			WRITE_BYTE( pNewest->m_flMoon * 85.0f );
			WRITE_SHORT( pNewest->pev->angles.y );
			WRITE_SHORT( pNewest->m_flMoonPitch * 100.0f );
			WRITE_SHORT( pNewest->m_flMoonSize * 100.0f );
			WRITE_BYTE( pNewest->m_flMoonPhase * 255.0f );
		}
		WRITE_SHORT( bound( 0.0f, fadeTime * 10.0f, 32767.0f ));
	MESSAGE_END();
}

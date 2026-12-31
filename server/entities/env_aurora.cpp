/*
env_aurora.cpp - polar lights in the sky
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "user_messages.h"

extern DLL_GLOBAL BOOL g_fGameOver;

#define SF_AURORA_ACTIVE	1

// The newest entity that is on decides.
class CEnvAurora : public CPointEntity
{
	DECLARE_CLASS( CEnvAurora, CPointEntity );
public:
	void Spawn( void );
	void KeyValue( KeyValueData *pkvd );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void UpdateOnRemove( void );
	void SendInitialState( CBaseEntity *pPlayer );
	STATE GetState( void ) { return IsActive() ? STATE_ON : STATE_OFF; }

	DECLARE_DATADESC();

private:
	bool IsActive( void ) const { return FBitSet( pev->spawnflags, SF_AURORA_ACTIVE ) != 0; }
	static void Send( CBaseEntity *pPlayer, float fadeTime );

	float	m_flStrength = 1.0f, m_flSpeed = 1.0f, m_flHeight = 8.0f;
	float	m_flFadeTime = 10.0f;
	float	m_flActivated = 0.0f;
	Vector	m_vecUpper = Vector( 150.0f, 60.0f, 220.0f );
};

LINK_ENTITY_TO_CLASS( env_aurora, CEnvAurora );

BEGIN_DATADESC( CEnvAurora )
	DEFINE_KEYFIELD( m_flStrength, FIELD_FLOAT, "strength" ),
	DEFINE_KEYFIELD( m_flSpeed, FIELD_FLOAT, "windspeed" ),
	DEFINE_KEYFIELD( m_flHeight, FIELD_FLOAT, "height" ),
	DEFINE_KEYFIELD( m_flFadeTime, FIELD_FLOAT, "fadetime" ),
	DEFINE_KEYFIELD( m_vecUpper, FIELD_VECTOR, "uppercolor" ),
	DEFINE_FIELD( m_flActivated, FIELD_TIME ),
END_DATADESC()

void CEnvAurora::KeyValue( KeyValueData *pkvd )
{
	pkvd->fHandled = TRUE;

	if( FStrEq( pkvd->szKeyName, "strength" ))
		m_flStrength = bound( 0.0f, (float)Q_atof( KeyNumber( pkvd )), 1.0f );
	else if( FStrEq( pkvd->szKeyName, "windspeed" ))
		m_flSpeed = bound( 0.0f, (float)Q_atof( KeyNumber( pkvd )), 20.0f );
	else if( FStrEq( pkvd->szKeyName, "height" ))
		m_flHeight = bound( 0.0f, (float)Q_atof( KeyNumber( pkvd )), 60.0f );
	else if( FStrEq( pkvd->szKeyName, "fadetime" ))
		m_flFadeTime = Q_max( (float)Q_atof( KeyNumber( pkvd )), 0.0f );
	else if( FStrEq( pkvd->szKeyName, "uppercolor" ))
		UTIL_StringToVector( (float *)m_vecUpper, pkvd->szValue );
	else
	{
		pkvd->fHandled = FALSE;
		BaseClass::KeyValue( pkvd );
	}
}

void CEnvAurora::Spawn( void )
{
	pev->solid = SOLID_NOT;
	pev->effects |= EF_NODRAW;

	if( FStringNull( pev->targetname ))
	{
		SetBits( pev->spawnflags, SF_AURORA_ACTIVE );
		m_flActivated = gpGlobals->time;	// the one made last decides
	}
}

void CEnvAurora::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if( !ShouldToggle( useType, IsActive( )))
		return;

	pev->spawnflags ^= SF_AURORA_ACTIVE;
	m_flActivated = gpGlobals->time;
	Send( NULL, m_flFadeTime );
}

void CEnvAurora::UpdateOnRemove( void )
{
	if( IsActive() && !g_fGameOver )
	{
		ClearBits( pev->spawnflags, SF_AURORA_ACTIVE );
		Send( NULL, m_flFadeTime );
	}
	BaseClass::UpdateOnRemove();
}

void CEnvAurora::SendInitialState( CBaseEntity *pPlayer )
{
	if( IsActive( ))
		Send( pPlayer, 0.0f );
}

void CEnvAurora::Send( CBaseEntity *pPlayer, float fadeTime )
{
	CEnvAurora *pNewest = NULL;
	CBaseEntity *pEntity = NULL;
	while(( pEntity = UTIL_FindEntityByClassname( pEntity, "env_aurora" )) != NULL )
	{
		CEnvAurora *pAurora = (CEnvAurora *)pEntity;
		if( pAurora->IsActive() && ( !pNewest || pAurora->m_flActivated > pNewest->m_flActivated ))
			pNewest = pAurora;
	}

	MESSAGE_BEGIN( pPlayer ? MSG_ONE : MSG_ALL, gmsgAurora, NULL, pPlayer ? pPlayer->edict() : NULL );
		WRITE_BYTE( pNewest != NULL );
		if( pNewest )
		{
			WRITE_BYTE( pNewest->m_flStrength * 255.0f );
			WRITE_SHORT( pNewest->pev->angles.y );
			WRITE_BYTE( pNewest->m_flHeight );
			WRITE_SHORT( pNewest->m_flSpeed * 100.0f );
			// rendercolor 0 0 0 means green
			Vector color = pNewest->pev->rendercolor;
			if( color == g_vecZero )
				color = Vector( 60.0f, 255.0f, 130.0f );
			WRITE_BYTE( color.x );
			WRITE_BYTE( color.y );
			WRITE_BYTE( color.z );
			WRITE_BYTE( pNewest->m_vecUpper.x );
			WRITE_BYTE( pNewest->m_vecUpper.y );
			WRITE_BYTE( pNewest->m_vecUpper.z );
		}
		WRITE_SHORT( bound( 0.0f, fadeTime * 10.0f, 32767.0f ));
	MESSAGE_END();
}

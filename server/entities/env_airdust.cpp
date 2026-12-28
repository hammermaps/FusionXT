/*
env_airdust.cpp - sand and dust in the air, see client/render/gl_precipitation.cpp
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "user_messages.h"

extern DLL_GLOBAL BOOL g_fGameOver;

#define SF_AIRDUST_ACTIVE	1

// The newest entity that is on decides.
class CEnvAirDust : public CPointEntity
{
	DECLARE_CLASS( CEnvAirDust, CPointEntity );
public:
	void Spawn( void );
	void KeyValue( KeyValueData *pkvd );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void UpdateOnRemove( void );
	void SendInitialState( CBaseEntity *pPlayer );
	STATE GetState( void ) { return IsActive() ? STATE_ON : STATE_OFF; }

	DECLARE_DATADESC();

private:
	bool IsActive( void ) const { return FBitSet( pev->spawnflags, SF_AIRDUST_ACTIVE ) != 0; }
	static void Send( CBaseEntity *pPlayer );

	float	m_flDensity = 0.5f, m_flSpeed = 0.0f, m_flSize = 1.0f;
	float	m_flActivated = 0.0f;
	BOOL	m_fIndoors = FALSE;	// below roofs as well
};

LINK_ENTITY_TO_CLASS( env_airdust, CEnvAirDust );

BEGIN_DATADESC( CEnvAirDust )
	DEFINE_KEYFIELD( m_flDensity, FIELD_FLOAT, "density" ),
	DEFINE_KEYFIELD( m_flSpeed, FIELD_FLOAT, "windspeed" ),
	DEFINE_KEYFIELD( m_flSize, FIELD_FLOAT, "motesize" ),
	DEFINE_FIELD( m_flActivated, FIELD_TIME ),
	DEFINE_KEYFIELD( m_fIndoors, FIELD_BOOLEAN, "indoors" ),
END_DATADESC()

void CEnvAirDust::KeyValue( KeyValueData *pkvd )
{
	const float value = Q_atof( KeyNumber( pkvd ));
	pkvd->fHandled = TRUE;

	if( FStrEq( pkvd->szKeyName, "density" ))
		m_flDensity = bound( 0.0f, value, 1.0f );
	else if( FStrEq( pkvd->szKeyName, "windspeed" ))
		m_flSpeed = bound( 0.0f, value, 1000.0f );
	else if( FStrEq( pkvd->szKeyName, "indoors" ))
		m_fIndoors = value != 0.0f;
	else if( FStrEq( pkvd->szKeyName, "motesize" ))
		m_flSize = value > 0.0f ? bound( 0.2f, value, 5.0f ) : 1.0f;
	else
	{
		pkvd->fHandled = FALSE;
		BaseClass::KeyValue( pkvd );
	}
}

void CEnvAirDust::Spawn( void )
{
	pev->solid = SOLID_NOT;
	pev->effects |= EF_NODRAW;

	if( FStringNull( pev->targetname ))
		SetBits( pev->spawnflags, SF_AIRDUST_ACTIVE );
}

void CEnvAirDust::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if( !ShouldToggle( useType, IsActive( )))
		return;

	pev->spawnflags ^= SF_AIRDUST_ACTIVE;
	m_flActivated = gpGlobals->time;
	Send( NULL );
}

void CEnvAirDust::UpdateOnRemove( void )
{
	if( IsActive() && !g_fGameOver )
	{
		ClearBits( pev->spawnflags, SF_AIRDUST_ACTIVE );
		Send( NULL );
	}
	BaseClass::UpdateOnRemove();
}

void CEnvAirDust::SendInitialState( CBaseEntity *pPlayer )
{
	if( IsActive( ))
		Send( pPlayer );
}

void CEnvAirDust::Send( CBaseEntity *pPlayer )
{
	CEnvAirDust *pNewest = NULL;
	CBaseEntity *pEntity = NULL;
	while(( pEntity = UTIL_FindEntityByClassname( pEntity, "env_airdust" )) != NULL )
	{
		CEnvAirDust *pDust = (CEnvAirDust *)pEntity;
		if( pDust->IsActive() && ( !pNewest || pDust->m_flActivated > pNewest->m_flActivated ))
			pNewest = pDust;
	}

	// rendercolor 0 0 0 means sand
	Vector color = pNewest ? pNewest->pev->rendercolor : g_vecZero;
	if( color == g_vecZero )
		color = Vector( 180.0f, 148.0f, 115.0f );
	const float yaw = pNewest ? DEG2RAD( pNewest->pev->angles.y ) : 0.0f;
	const float speed = pNewest ? pNewest->m_flSpeed : 0.0f;

	MESSAGE_BEGIN( pPlayer ? MSG_ONE : MSG_ALL, gmsgAirDust, NULL, pPlayer ? pPlayer->edict() : NULL );
		WRITE_BYTE( pNewest ? (int)( pNewest->m_flDensity * 100.0f ) : 0 );
		WRITE_BYTE( color.x );
		WRITE_BYTE( color.y );
		WRITE_BYTE( color.z );
		WRITE_SHORT( (int)( cosf( yaw ) * speed ));
		WRITE_SHORT( (int)( sinf( yaw ) * speed ));
		WRITE_BYTE( pNewest ? (int)( pNewest->m_flSize * 50.0f ) : 50 );
		WRITE_BYTE( pNewest ? pNewest->m_fIndoors : 0 );
	MESSAGE_END();
}

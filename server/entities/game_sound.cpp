/*
game_sound.cpp - a sound which the players hear without a place in the map
Copyright (C) 2026 PrimeXT contributors
Derived from halflife-featureful, Half Life 1 SDK license (LICENSES/Half-Life-1-SDK.txt):
Half Life 1 SDK Copyright(c) Valve Corp. Free distribution only.
SPDX-License-Identifier: LicenseRef-Half-Life-1-SDK
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "user_messages.h"
#include "gamerules.h"

#define SF_GAMESOUND_ALLPLAYERS	BIT( 0 )
#define SF_GAMESOUND_ONLY_ONCE		BIT( 1 )

#define GAMESOUND_WAIT_TIME		2.0f	// for a player who is still joining
#define GAMESOUND_MAX_SAMPLE		128

class CGameSound : public CPointEntity
{
	DECLARE_CLASS( CGameSound, CPointEntity );
public:
	void Spawn( void ) override;
	void Precache( void ) override;
	void KeyValue( KeyValueData *pkvd ) override;
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override;

	DECLARE_DATADESC();
private:
	bool Send( CBaseEntity *pActivator, bool stop );
	void Finish( void );
	void WaitThink( void );

	EHANDLE	m_hActivator;
	float	m_flWaitUntil = 0.0f;
};

LINK_ENTITY_TO_CLASS( game_sound, CGameSound );

BEGIN_DATADESC( CGameSound )
	DEFINE_FIELD( m_hActivator, FIELD_EHANDLE ),
	DEFINE_FIELD( m_flWaitUntil, FIELD_TIME ),
	DEFINE_FUNCTION( WaitThink ),
END_DATADESC()

void CGameSound::Spawn( void )
{
	BaseClass::Spawn();
	Precache();

	if( pev->health <= 0.0f )
		pev->health = 10.0f;	// volume, 10 is the loudest

	if( FStringNull( pev->message ))
		ALERT( at_warning, "game_sound \"%s\" has no sound\n", GetTargetname( ));
}

void CGameSound::Precache( void )
{
	if( !FStringNull( pev->message ))
		UTIL_PrecacheSound( pev->message );
}

void CGameSound::KeyValue( KeyValueData *pkvd )
{
	if( FStrEq( pkvd->szKeyName, "volume" ))
	{
		pev->health = Q_atof( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else BaseClass::KeyValue( pkvd );
}

// false if there is nobody who could hear it
bool CGameSound::Send( CBaseEntity *pActivator, bool stop )
{
	CBaseEntity *single = pActivator && pActivator->IsPlayer() ? pActivator : NULL;
	const bool all = FBitSet( pev->spawnflags, SF_GAMESOUND_ALLPLAYERS ) || ( !single && g_pGameRules->IsCoOp( ));

	if( !all && !single && !g_pGameRules->IsMultiplayer( ))
		single = UTIL_PlayerByIndex( 1 );

	bool sent = false;

	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBasePlayer *player = static_cast<CBasePlayer *>( UTIL_PlayerByIndex( i ));

		if( !player || !player->IsNetClient() || !player->m_fGameHUDInitialized )
			continue;
		if( !all && player != single )
			continue;

		MESSAGE_BEGIN( MSG_ONE, gmsgGameSound, NULL, player->pev );
			WRITE_BYTE( stop ? 1 : 0 );
			WRITE_BYTE( (int)( bound( 0.0f, pev->health * 0.1f, 1.0f ) * 255.0f ));
			WRITE_STRING( STRING( pev->message ));
		MESSAGE_END();
		sent = true;
	}
	return sent;
}

void CGameSound::Finish( void )
{
	SetThink( NULL );

	if( FBitSet( pev->spawnflags, SF_GAMESOUND_ONLY_ONCE ))
		UTIL_Remove( this );
}

void CGameSound::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if( FStringNull( pev->message ))
		return;

	if( Q_strlen( STRING( pev->message )) > GAMESOUND_MAX_SAMPLE )
	{
		ALERT( at_warning, "game_sound \"%s\": the name of the sound is too long\n", GetTargetname( ));
		return;
	}

	if( useType == USE_OFF )
	{
		SetThink( NULL );
		Send( pActivator, true );
		return;
	}

	if( Send( pActivator, false ))
	{
		Finish();
		return;
	}

	// for example fired while the map starts
	m_hActivator = pActivator;
	m_flWaitUntil = gpGlobals->time + GAMESOUND_WAIT_TIME;
	SetThink( &CGameSound::WaitThink );
	SetNextThink( 0.1f );
}

void CGameSound::WaitThink( void )
{
	if( Send( m_hActivator, false ) || gpGlobals->time >= m_flWaitUntil )
		Finish();
	else SetNextThink( 0.1f );
}

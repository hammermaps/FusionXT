// Copyright (C) 2026 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A checkpoint of a cooperative game: once the team has reached it, its players spawn there.

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "gamerules.h"
#include "coop.h"

#define SF_CHECKPOINT_USE_ONLY	BIT( 0 )	// touching it does nothing
#define SF_CHECKPOINT_ALL	BIT( 1 )	// all living players have to be there
#define SF_CHECKPOINT_HIDDEN	BIT( 2 )

#define CHECKPOINT_SPRITE	"sprites/glow01.spr"

class CCoopCheckpoint : public CBaseDelay
{
	DECLARE_CLASS( CCoopCheckpoint, CBaseDelay );
public:
	void Precache( void ) override;
	void Spawn( void ) override;
	void KeyValue( KeyValueData *pkvd ) override;
	void Touch( CBaseEntity *pOther ) override;
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override;
	int ObjectCaps( void ) override { return ( BaseClass::ObjectCaps() & ~FCAP_ACROSS_TRANSITION ) | FCAP_IMPULSE_USE; }
	STATE GetState( void ) override { return m_bReached ? STATE_ON : STATE_OFF; }

	DECLARE_DATADESC();

private:
	bool TeamIsHere( CBasePlayer *player );
	void Reach( CBaseEntity *pActivator );
	void ShowState( void );

	bool	m_bReached = false;
	float	m_flRadius = 256.0f;
	float	m_flNextHint = 0.0f;
};

LINK_ENTITY_TO_CLASS( coop_checkpoint, CCoopCheckpoint );

BEGIN_DATADESC( CCoopCheckpoint )
	DEFINE_FIELD( m_bReached, FIELD_BOOLEAN ),
	DEFINE_KEYFIELD( m_flRadius, FIELD_FLOAT, "radius" ),
END_DATADESC()

void CCoopCheckpoint::KeyValue( KeyValueData *pkvd )
{
	if( FStrEq( pkvd->szKeyName, "radius" ))
	{
		m_flRadius = Q_atof( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else BaseClass::KeyValue( pkvd );
}

void CCoopCheckpoint::Precache( void )
{
	PRECACHE_MODEL( FStringNull( pev->model ) ? CHECKPOINT_SPRITE : STRING( pev->model ));
	UTIL_PrecacheSound( "buttons/bell1.wav" );
}

void CCoopCheckpoint::Spawn( void )
{
	Precache();
	SET_MODEL( edict(), FStringNull( pev->model ) ? CHECKPOINT_SPRITE : STRING( pev->model ));
	pev->movetype = MOVETYPE_NONE;
	pev->solid = SOLID_TRIGGER;
	UTIL_SetSize( pev, Vector( -32, -32, -36 ), Vector( 32, 32, 36 ));
	RelinkEntity( TRUE );
	ShowState();
}

// red as long as nobody has been there, green after that
void CCoopCheckpoint::ShowState( void )
{
	pev->rendermode = kRenderTransAdd;
	pev->renderfx = kRenderFxNoDissipation;
	pev->renderamt = FBitSet( pev->spawnflags, SF_CHECKPOINT_HIDDEN ) ? 0 : 180;
	pev->rendercolor = m_bReached ? Vector( 60, 255, 90 ) : Vector( 255, 90, 40 );
	if( pev->scale == 0.0f )
		pev->scale = 0.5f;
}

bool CCoopCheckpoint::TeamIsHere( CBasePlayer *toucher )
{
	int present = 0, total = 0;
	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBaseEntity *player = UTIL_PlayerByIndex( i );
		if( !player || !player->IsAlive() || FBitSet( player->pev->flags, FL_SPECTATOR ))
			continue;
		total++;
		if(( player->GetAbsOrigin() - GetAbsOrigin( )).Length() <= m_flRadius )
			present++;
	}
	if( present >= total )
		return true;

	if( gpGlobals->time >= m_flNextHint )
	{
		m_flNextHint = gpGlobals->time + 2.0f;
		UTIL_ShowMessage( UTIL_VarArgs( "Checkpoint: waiting for the team (%d/%d)", present, total ), toucher );
		ALERT( at_aiconsole, "coop: checkpoint \"%s\" waits for the team (%d/%d)\n", GetTargetname(), present, total );
	}
	return false;
}

void CCoopCheckpoint::Reach( CBaseEntity *pActivator )
{
	// going back to an earlier one does not move the spawn point back
	if( m_bReached )
		return;
	m_bReached = true;
	ShowState();
	Coop_SetCheckpoint( this );

	const bool byPlayer = pActivator && pActivator->IsPlayer();
	ALERT( at_aiconsole, "coop: checkpoint \"%s\" reached by %s\n", GetTargetname(), byPlayer ? STRING( pActivator->pev->netname ) : "the map" );
	if( g_pGameRules->IsCoOp( ))
	{
		UTIL_ShowMessageAll( FStringNull( pev->message ) ? "Checkpoint reached" : STRING( pev->message ));
		EMIT_SOUND( edict(), CHAN_STATIC, "buttons/bell1.wav", VOL_NORM, ATTN_NONE );
	}
	SUB_UseTargets( pActivator, USE_TOGGLE, 0 );
}

void CCoopCheckpoint::Touch( CBaseEntity *pOther )
{
	if( m_bReached || FBitSet( pev->spawnflags, SF_CHECKPOINT_USE_ONLY ) || !pOther || !pOther->IsPlayer() || !pOther->IsAlive( ))
		return;
	if( FBitSet( pev->spawnflags, SF_CHECKPOINT_ALL ) && !TeamIsHere( (CBasePlayer *)pOther ))
		return;
	Reach( pOther );
}

void CCoopCheckpoint::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	// the logic of the map does not have to be anywhere
	if( pCaller && pCaller->IsPlayer( ))
	{
		if( !pCaller->IsAlive() || ( FBitSet( pev->spawnflags, SF_CHECKPOINT_ALL ) && !TeamIsHere( (CBasePlayer *)pCaller )))
			return;
	}
	Reach( pActivator );
}

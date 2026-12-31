/*
trigger_team_gather.cpp - calls the team to a zone and only then fires its target
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "talkmonster.h"
#include "player.h"
#include "triggers.h"
#include "team_order.h"
#include "gamerules.h"
#include "coop.h"

#define SF_GATHER_TELEPORT		BIT( 0 )	// no walking, they are there at once
#define SF_GATHER_ON_TOUCH		BIT( 1 )	// the player entering the zone calls
#define SF_GATHER_NO_PLAYER		BIT( 2 )	// does not wait for the player
#define SF_GATHER_ONCE			BIT( 3 )
#define SF_GATHER_TELEPORT_LATE		BIT( 4 )	// after the timeout the missing ones are moved
#define SF_GATHER_STAY			BIT( 5 )	// keeps them there until it is switched off
#define SF_GATHER_CROUCH		BIT( 6 )

#define GATHER_TEAM		8
#define GATHER_REACHED		48.0f

enum gather_state_t
{
	GATHER_IDLE = 0,
	GATHER_CALLING,
	GATHER_HOLDING,
};

class CTriggerTeamGather : public CBaseTrigger
{
	DECLARE_CLASS( CTriggerTeamGather, CBaseTrigger );
public:
	void Spawn( void ) override;
	void KeyValue( KeyValueData *pkvd ) override;
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override;
	STATE GetState( void ) override { return m_iState == GATHER_IDLE ? STATE_OFF : STATE_ON; }

	DECLARE_DATADESC();

private:
	void GatherTouch( CBaseEntity *pOther );
	void GatherThink( void );
	void Call( CBaseEntity *activator );
	void Release( void );
	void ChoosePlaces( void );
	bool IsInside( const Vector &point, float margin ) const;
	bool PlayerAt( const Vector &place ) const;
	bool PlayerInside( void ) const;
	bool IsThere( CTalkMonster *member, int i );
	CTalkMonster *Member( int i );

	string_t	m_iszSpot = 0;
	string_t	m_iszFailTarget = 0;
	float		m_flTimeout = 20.0f;
	float		m_flDeadline = 0.0f;
	float		m_flNextOrder = 0.0f;
	float		m_flLastTouch = 0.0f;
	int		m_iState = GATHER_IDLE;
	int		m_iCount = 0;
	BOOL		m_bUsed = FALSE;
	EHANDLE		m_hMembers[GATHER_TEAM];
	Vector		m_vecPlaces[GATHER_TEAM];
	int		m_iFollowed[GATHER_TEAM];
	EHANDLE		m_hCaller;
};

LINK_ENTITY_TO_CLASS( trigger_team_gather, CTriggerTeamGather );

BEGIN_DATADESC( CTriggerTeamGather )
	DEFINE_KEYFIELD( m_iszSpot, FIELD_STRING, "spot" ),
	DEFINE_KEYFIELD( m_iszFailTarget, FIELD_STRING, "fail_target" ),
	DEFINE_KEYFIELD( m_flTimeout, FIELD_FLOAT, "timeout" ),
	DEFINE_FIELD( m_flDeadline, FIELD_TIME ),
	DEFINE_FIELD( m_flLastTouch, FIELD_TIME ),
	DEFINE_FIELD( m_iState, FIELD_INTEGER ),
	DEFINE_FIELD( m_iCount, FIELD_INTEGER ),
	DEFINE_FIELD( m_bUsed, FIELD_BOOLEAN ),
	DEFINE_ARRAY( m_hMembers, FIELD_EHANDLE, GATHER_TEAM ),
	DEFINE_ARRAY( m_vecPlaces, FIELD_POSITION_VECTOR, GATHER_TEAM ),
	DEFINE_ARRAY( m_iFollowed, FIELD_INTEGER, GATHER_TEAM ),
	DEFINE_FIELD( m_hCaller, FIELD_EHANDLE ),
	DEFINE_FUNCTION( GatherTouch ),
	DEFINE_FUNCTION( GatherThink ),
END_DATADESC()

void CTriggerTeamGather::KeyValue( KeyValueData *pkvd )
{
	pkvd->fHandled = TRUE;
	if( FStrEq( pkvd->szKeyName, "spot" ))
		m_iszSpot = ALLOC_STRING( pkvd->szValue );
	else if( FStrEq( pkvd->szKeyName, "fail_target" ))
		m_iszFailTarget = ALLOC_STRING( pkvd->szValue );
	else if( FStrEq( pkvd->szKeyName, "timeout" ))
		m_flTimeout = Q_max( Q_atof( KeyNumber( pkvd )), 0.0f );
	else
	{
		pkvd->fHandled = FALSE;
		BaseClass::KeyValue( pkvd );
	}
}

void CTriggerTeamGather::Spawn( void )
{
	InitTrigger();
	SetTouch( &CTriggerTeamGather::GatherTouch );
}

void CTriggerTeamGather::GatherTouch( CBaseEntity *pOther )
{
	if( !FBitSet( pev->spawnflags, SF_GATHER_ON_TOUCH ) || !pOther->IsPlayer() || !pOther->IsAlive( ))
		return;

	// called on entering: whoever stays in the zone does not call again and again
	const bool entered = gpGlobals->time - m_flLastTouch > 0.5f;
	m_flLastTouch = gpGlobals->time;
	if( entered && m_iState == GATHER_IDLE && !m_bUsed && UTIL_IsMasterTriggered( m_sMaster, pOther ))
		Call( pOther );
}

void CTriggerTeamGather::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if( useType == USE_OFF || ( m_iState == GATHER_HOLDING && useType == USE_TOGGLE ))
		Release();
	else if( m_iState == GATHER_IDLE && !m_bUsed && UTIL_IsMasterTriggered( m_sMaster, pActivator ))
		Call( pActivator );
	// pressed again while they are on their way: nothing changes
}

bool CTriggerTeamGather::PlayerAt( const Vector &place ) const
{
	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBaseEntity *player = UTIL_PlayerByIndex( i );
		if( player && ( player->GetAbsOrigin() - place ).Length2D() < 48.0f )
			return true;
	}
	return false;
}

// one of the players has to be there
bool CTriggerTeamGather::PlayerInside( void ) const
{
	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBaseEntity *player = UTIL_PlayerByIndex( i );
		if( player && player->IsAlive() && IsInside( player->GetAbsOrigin(), -16.0f ))
			return true;
	}
	return false;
}

bool CTriggerTeamGather::IsInside( const Vector &point, float margin ) const
{
	return point.x > pev->absmin.x + margin && point.x < pev->absmax.x - margin
		&& point.y > pev->absmin.y + margin && point.y < pev->absmax.y - margin
		&& point.z > pev->absmin.z - 24.0f && point.z < pev->absmax.z + 24.0f;
}

CTalkMonster *CTriggerTeamGather::Member( int i )
{
	CBaseEntity *entity = m_hMembers[i];
	if( !entity || !entity->IsAlive( ))
		return NULL;
	CBaseMonster *monster = entity->MyMonsterPointer();
	return monster ? monster->MyTalkMonsterPointer() : NULL;
}

// the named spots, else a grid in the zone, the middle first
void CTriggerTeamGather::ChoosePlaces( void )
{
	int found = 0;
	if( m_iszSpot )
	{
		CBaseEntity *spot = NULL;
		while( found < m_iCount && ( spot = UTIL_FindEntityByTargetname( spot, STRING( m_iszSpot ))) != NULL )
			m_vecPlaces[found++] = spot->GetAbsOrigin();
		// fewer spots than members: the others stand in the zone
	}

	const Vector middle = ( pev->absmin + pev->absmax ) * 0.5f;
	for( int ring = 0; ring <= 8 && found < m_iCount; ring++ )
	{
		for( int x = -ring; x <= ring && found < m_iCount; x++ )
		{
			for( int y = -ring; y <= ring && found < m_iCount; y++ )
			{
				if( Q_max( abs( x ), abs( y )) != ring )
					continue;

				Vector place( middle.x + x * 48.0f, middle.y + y * 48.0f, pev->absmin.z + 1.0f );
				if( !IsInside( place, 17.0f ) || PlayerAt( place ))
					continue;

				TraceResult tr;
				UTIL_TraceHull( place + Vector( 0, 0, 45 ), place + Vector( 0, 0, 5 ), ignore_monsters, human_hull, edict(), &tr );
				if( tr.fStartSolid )
					continue;
				place.z = tr.vecEndPos.z - 36.0f;
				m_vecPlaces[found++] = place;
			}
		}
	}

	// a zone too small for all: the rest shares the middle
	while( found < m_iCount )
		m_vecPlaces[found++] = Vector( middle.x, middle.y, pev->absmin.z + 1.0f );
}

void CTriggerTeamGather::Call( CBaseEntity *activator )
{
	m_hCaller = activator;
	m_iCount = 0;
	for( int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities && m_iCount < GATHER_TEAM; i++ )
	{
		edict_t *edict = INDEXENT( i );
		if( !edict || edict->free || !FBitSet( edict->v.flags, FL_MONSTER ))
			continue;

		CBaseEntity *entity = CBaseEntity::Instance( edict );
		CBaseMonster *monster = entity ? entity->MyMonsterPointer() : NULL;
		CTalkMonster *member = monster ? monster->MyTalkMonsterPointer() : NULL;
		if( !member || !member->IsTeammate() || !member->IsAlive() || member->m_pCine )
			continue;
		m_hMembers[m_iCount] = member;
		m_iFollowed[m_iCount] = member->IsFollowing();
		m_iCount++;
	}

	ChoosePlaces();
	m_iState = GATHER_CALLING;
	m_flDeadline = m_flTimeout > 0.0f ? gpGlobals->time + m_flTimeout : 0.0f;
	m_flNextOrder = 0.0f;

	if( FBitSet( pev->spawnflags, SF_GATHER_TELEPORT ))
	{
		for( int i = 0; i < m_iCount; i++ )
		{
			if( CTalkMonster *member = Member( i ))
				member->Summon( m_vecPlaces[i], activator, true );
		}
	}
	else if( pev->message && m_iCount )
	{
		CBasePlayer *players[COOP_MAX_PLAYERS];
		const int count = Coop_TargetPlayers( activator, players );
		// without a player as activator only a cooperative game says it
		for( int i = 0; i < count && ( g_pGameRules->IsCoOp() || ( activator && activator->IsPlayer( ))); i++ )
			UTIL_ShowMessage( STRING( pev->message ), players[i] );
	}

	SetThink( &CTriggerTeamGather::GatherThink );
	SetNextThink( 0.1f );
}

bool CTriggerTeamGather::IsThere( CTalkMonster *member, int i )
{
	if( member->IsMoving( ))
		return false;
	// inside each other: the later one has to go on to its own place
	for( int j = 0; j < i; j++ )
	{
		CBaseEntity *other = m_hMembers[j];
		if( other && ( other->GetAbsOrigin() - member->GetAbsOrigin( )).Length2D() < 24.0f )
			return false;
	}
	if(( member->GetAbsOrigin() - m_vecPlaces[i] ).Length2D() <= GATHER_REACHED )
		return true;
	// without named spots anywhere in the zone will do
	return !m_iszSpot && IsInside( member->GetAbsOrigin(), 8.0f );
}

void CTriggerTeamGather::GatherThink( void )
{
	SetNextThink( 0.2f );
	CBaseEntity *caller = m_hCaller;

	const bool late = m_flDeadline != 0.0f && gpGlobals->time > m_flDeadline;
	const bool order = gpGlobals->time >= m_flNextOrder;
	if( order )
		m_flNextOrder = gpGlobals->time + 3.0f;

	bool missing = false;
	for( int i = 0; i < m_iCount; i++ )
	{
		CTalkMonster *member = Member( i );
		if( !member || member->IsDown( ) || IsThere( member, i ))
			continue;
		missing = true;
		if( order && !late && !member->IsWalkingToSpot( ))
			member->Summon( m_vecPlaces[i], caller, false );
	}

	if( missing && late )
	{
		if( !FBitSet( pev->spawnflags, SF_GATHER_TELEPORT_LATE ))
		{
			UTIL_FireTargets( STRING( m_iszFailTarget ), caller, this, USE_TOGGLE );
			Release();
			return;
		}
		for( int i = 0; i < m_iCount; i++ )
		{
			CTalkMonster *member = Member( i );
			if( member && !IsThere( member, i ))
				member->Summon( m_vecPlaces[i], caller, true );
		}
		return;	// fires with the next step
	}

	if( missing || ( !FBitSet( pev->spawnflags, SF_GATHER_NO_PLAYER ) && !PlayerInside( )))
		return;

	// those on the ground cannot walk: they are carried along
	for( int i = 0; i < m_iCount; i++ )
	{
		CTalkMonster *member = Member( i );
		if( member && member->IsDown() && !IsThere( member, i ))
			member->Summon( m_vecPlaces[i], caller, true );
	}

	if( FBitSet( pev->spawnflags, SF_GATHER_ONCE ))
		m_bUsed = TRUE;

	if( FBitSet( pev->spawnflags, SF_GATHER_STAY ))
	{
		m_iState = GATHER_HOLDING;
		for( int i = 0; i < m_iCount; i++ )
		{
			CTalkMonster *member = Member( i );
			if( member && !member->IsDown( ))
				member->GiveOrder( FBitSet( pev->spawnflags, SF_GATHER_CROUCH ) ? ORDER_COVER : ORDER_WAIT, member->GetAbsOrigin(), caller );
		}
		SetThink( NULL );
		DontThink();
	}
	else Release();

	SUB_UseTargets( caller, USE_TOGGLE, 0 );
}

// the ones who followed do so again, the others stay where they are
void CTriggerTeamGather::Release( void )
{
	CBaseEntity *caller = m_hCaller;
	for( int i = 1; i <= gpGlobals->maxClients && !caller; i++ )
		caller = UTIL_PlayerByIndex( i );

	for( int i = 0; i < m_iCount && m_iState != GATHER_IDLE; i++ )
	{
		CTalkMonster *member = Member( i );
		if( member && !member->IsDown() && caller )
			member->GiveOrder( m_iFollowed[i] ? ORDER_FOLLOW : ORDER_WAIT, member->GetAbsOrigin(), caller );
	}
	m_iState = GATHER_IDLE;
	SetThink( NULL );
	DontThink();
}

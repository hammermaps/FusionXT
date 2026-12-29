/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "talkmonster.h"
#include "player.h"
#include "ai_hybrid.h"
#include "team_order.h"

#define ORDER_REACHED	48.0f

static bool Order_Fits( const Vector &spot, edict_t *ignore )
{
	TraceResult tr;
	UTIL_TraceHull( spot + Vector( 0, 0, 37 ), spot + Vector( 0, 0, 37 ), ignore_monsters, human_hull, ignore, &tr );
	return !tr.fStartSolid;
}

// holds the order: back to the spot when it is calm
void CTalkMonster::AIOrder( void )
{
	if( m_iOrder == ORDER_FOLLOW || m_bDown || gpGlobals->time < m_flNextOrder
		|| ( m_MonsterState != MONSTERSTATE_IDLE && m_MonsterState != MONSTERSTATE_ALERT )
		|| ( m_hEnemy != NULL && HasConditions( bits_COND_SEE_ENEMY )))
		return;
	m_flNextOrder = gpGlobals->time + 0.5f;

	if( IsMoving( ))
		return;
	// there, or it cannot get any closer
	if(( m_vecOrder - GetAbsOrigin( )).Length2D() > ORDER_REACHED && m_iOrderTries < 3 )
	{
		m_iOrderTries++;
		Duck( false );
		WalkToSpot( m_vecOrder );
		return;
	}
	m_iOrderTries = 0;
	m_vecOrder = GetAbsOrigin();
	if( m_iOrder == ORDER_MOVE )
		m_iOrder = ORDER_WAIT;	// the team display shows that it has arrived
	else if( m_iOrder == ORDER_COVER && !m_bTrailDucked )
		Duck( true );
}

void CTalkMonster::GiveOrder( int order, const Vector &spot, CBaseEntity *player )
{
	m_iOrder = ORDER_FOLLOW;
	Duck( false );
	if( order == ORDER_FOLLOW )
	{
		StartFollowing( player );
		return;
	}
	StopFollowing( TRUE );
	m_iOrder = order;
	m_vecOrder = order == ORDER_WAIT ? GetAbsOrigin() : spot;
	m_flNextOrder = gpGlobals->time + 0.1f;
	m_iOrderTries = 0;
}

// "team_order <order> <teammate or 0 for all> [x y z]"
void Team_Order( CBasePlayer *player, int order, int only, const Vector &spot )
{
	if( !AI_Setting( AI_EXT_ORDERS ) || order < 0 || order >= ORDER_COUNT )
		return;

	std::vector<CTalkMonster *> team;
	CTalkMonster *chosen = NULL;
	for( int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities; i++ )
	{
		edict_t *edict = INDEXENT( i );
		if( !edict || edict->free || !FBitSet( edict->v.flags, FL_MONSTER ))
			continue;

		CBaseEntity *entity = CBaseEntity::Instance( edict );
		CBaseMonster *monster = entity ? entity->MyMonsterPointer() : NULL;
		CTalkMonster *member = monster ? monster->MyTalkMonsterPointer() : NULL;
		if( !member || !member->IsTeammate() || !member->IsAlive() || member->IsDown() || member->m_pCine )
			continue;
		team.push_back( member );
		if( i == only )
			chosen = member;
	}
	if( only > 0 )
	{
		// one who cannot take it: nobody else gets it instead
		if( !chosen )
			return;
		team.assign( 1, chosen );
	}

	// beside each other, the first one on the spot itself
	int place = 0;
	for( CTalkMonster *member : team )
	{
		Vector own = spot;
		while( place > 0 && place <= 12 )
		{
			const float angle = ( place - 1 ) * (float)M_PI / 3.0f;
			const float radius = place > 6 ? 112.0f : 56.0f;
			own = spot + Vector( cos( angle ) * radius, sin( angle ) * radius, 0 );
			if( Order_Fits( own, member->edict( )))
				break;
			own = spot;
			place++;
		}
		place++;
		member->GiveOrder( order, own, player );
	}
}

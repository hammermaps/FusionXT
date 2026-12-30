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
#include "hud_notice.h"

#define ORDER_REACHED	48.0f

static bool Order_Fits( const Vector &spot, edict_t *ignore )
{
	TraceResult tr;
	UTIL_TraceHull( spot + Vector( 0, 0, 37 ), spot + Vector( 0, 0, 37 ), ignore_monsters, human_hull, ignore, &tr );
	return !tr.fStartSolid;
}

// An order is only a goal. The monster goes after it by itself when it picks a
// new schedule and has nothing more urgent to do; nothing it is doing is broken off.
// This keeps track of arriving and of the crouch at a cover spot.
void CTalkMonster::AIOrder( void )
{
	const bool standing = !IsMoving() && !m_bDown && !m_pCine && m_MonsterState != MONSTERSTATE_COMBAT
		&& ( m_IdealActivity == ACT_IDLE || m_IdealActivity == ACT_IDLE_ANGRY || m_IdealActivity == ACT_SIGNAL3
			|| m_IdealActivity == ACT_TURN_LEFT || m_IdealActivity == ACT_TURN_RIGHT );

	// the borrowed crouch has still legs: up as soon as anything else is done
	if( m_bOrderDucked )
	{
		if( !standing || m_iOrder != ORDER_COVER )
		{
			if( Duck( false ))
				m_bOrderDucked = false;
		}
		else DuckPose( false );
	}

	if( m_iOrder == ORDER_FOLLOW || !standing || IsWalkingToSpot( ))
		return;

	// there, or it cannot get any closer
	if(( m_vecOrder - GetAbsOrigin( )).Length2D() > ORDER_REACHED && m_iOrderTries < 3 )
		return;
	m_iOrderTries = 0;
	m_vecOrder = GetAbsOrigin();
	if( m_iOrder == ORDER_MOVE )
		m_iOrder = ORDER_WAIT;	// the team display shows that it has arrived
	else if( m_iOrder == ORDER_COVER && !m_bTrailDucked && Duck( true ))
		m_bOrderDucked = true;
}

void CTalkMonster::GiveOrder( int order, const Vector &spot, CBaseEntity *player )
{
	m_iOrder = ORDER_FOLLOW;
	m_iOrderTries = 0;
	if( order == ORDER_FOLLOW )
	{
		StartFollowing( player );
		return;
	}
	StopFollowing( TRUE );
	m_iOrder = order;
	m_vecOrder = order == ORDER_WAIT ? GetAbsOrigin() : spot;

	// at ease it may think again at once, in a fight it first finishes that
	if( m_MonsterState == MONSTERSTATE_IDLE || m_MonsterState == MONSTERSTATE_ALERT )
	{
		RouteClear();
		ClearSchedule();
	}
}

void CTalkMonster::Summon( const Vector &spot, CBaseEntity *player, bool atOnce )
{
	m_bSummoned = true;
	if( !atOnce )
	{
		GiveOrder( ORDER_MOVE, spot, player );
		return;
	}

	if( !m_bDown )
	{
		GiveOrder( ORDER_WAIT, spot, player );
		m_vecOrder = spot;
		RouteClear();
		ClearSchedule();
	}
	UTIL_SetOrigin( this, spot + Vector( 0, 0, 1 ));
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

	if( order == ORDER_TURRET_AUTO )
	{
		// off if any of them may, otherwise on for all
		bool any = false;
		for( CTalkMonster *member : team )
			any = any || ( member->HasTurrets() && member->AutoTurret( ));
		for( CTalkMonster *member : team )
			member->SetAutoTurret( !any );
		UTIL_HudNotice( player, notice_t::Info, "Team", any ? "Auto turret off" : "Auto turret on" );
		return;
	}

	if( order == ORDER_TURRET_REMOVE )
	{
		for( CTalkMonster *member : team )
		{
			if( member->DismantleTurret( ))
				return;
		}
		UTIL_HudNotice( player, notice_t::Info, "Team", "No turret to take down" );
		return;
	}

	// only one who can build takes this, and it is not a place to stand
	if( order == ORDER_TURRET )
	{
		for( CTalkMonster *member : team )
		{
			if( member->BuildTurret( spot ))
				return;
		}
		UTIL_HudNotice( player, notice_t::Info, "Team", "No engineer can build a turret now" );
		return;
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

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
#include "user_messages.h"
#include "ai_hybrid.h"
#include <string>
#include <vector>
#include "turret_timer.h"

#define TEAM_SHOWN		6
#define TEAM_FLAG_DOWN	1
#define TEAM_FLAG_MEDIC	2
#define TEAM_FLAG_ENGINEER	16	// has turrets to build
#define TEAM_FLAG_AUTO		32	// and may do it on its own

struct team_entry_t
{
	int		entity;
	std::string	name;
	int		health;	// percent
	int		flags;
	int		extra;	// down: seconds left, medic: revives left
	std::vector<int> turrets;	// percent left of each
};

static const char *Team_RoleName( CTalkMonster *member )
{
	if( !FStringNull( member->m_iszTeamName ))
		return STRING( member->m_iszTeamName );

	static const struct { const char *classname, *role; } roles[] =
	{
		{ "monster_human_medic_ally", "Medic" },
		{ "monster_human_torch_ally", "Engineer" },
		{ "monster_human_grunt_ally", "Soldier" },
		{ "monster_barney", "Guard" },
		{ "monster_scientist", "Scientist" },
	};
	for( const auto &entry : roles )
	{
		if( FClassnameIs( member->pev, entry.classname ))
			return entry.role;
	}
	return "Team";
}

// tells the HUD of the first player about the team, when something changes
void CBasePlayer::UpdateTeamStatus( void )
{
	if( gpGlobals->time < m_flNextTeamUpdate )
		return;
	m_flNextTeamUpdate = gpGlobals->time + 0.25f;

	// every player, the rest is for the first one
	const int storyHud = AI_Setting( AI_EXT_STORY_HUD ) != 0;
	if( storyHud != m_iStoryHudSent )
	{
		m_iStoryHudSent = storyHud;
		MESSAGE_BEGIN( MSG_ONE, gmsgStoryHud, NULL, pev );
			WRITE_BYTE( storyHud );
		MESSAGE_END();
	}

	if( entindex() != 1 )
		return;

	const int wounds = AI_Setting( AI_EXT_WOUNDS ) != 0;
	if( wounds != m_iWoundsSent )
	{
		m_iWoundsSent = wounds;
		MESSAGE_BEGIN( MSG_ONE, gmsgWounds, NULL, pev );
			WRITE_BYTE( wounds );
		MESSAGE_END();
	}

	const int orders = AI_Setting( AI_EXT_ORDERS ) != 0;
	if( orders != m_iOrdersSent )
	{
		m_iOrdersSent = orders;
		MESSAGE_BEGIN( MSG_ONE, gmsgTeamOrders, NULL, pev );
			WRITE_BYTE( orders );
		MESSAGE_END();
	}

	std::vector<team_entry_t> team;
	// the orders need the members too, they show the cards only while choosing
	const bool visible = AI_Setting( AI_EXT_HUD ) != 0;
	const bool shown = visible || orders != 0;
	for( int i = gpGlobals->maxClients + 1; shown && i < gpGlobals->maxEntities && (int)team.size() < TEAM_SHOWN; i++ )
	{
		edict_t *edict = INDEXENT( i );
		if( !edict || edict->free || !FBitSet( edict->v.flags, FL_MONSTER ))
			continue;

		CBaseEntity *entity = CBaseEntity::Instance( edict );
		CBaseMonster *monster = entity ? entity->MyMonsterPointer() : NULL;
		CTalkMonster *member = monster ? monster->MyTalkMonsterPointer() : NULL;
		if( !member || !member->IsTeammate() || !member->IsAlive( ))
			continue;

		team_entry_t entry;
		entry.entity = i;
		entry.name = Team_RoleName( member );
		entry.health = (int)( 100.0f * member->pev->health / Q_max( member->pev->max_health, 1.0f ) + 0.5f );
		entry.health = bound( 0, entry.health, 100 );
		entry.flags = FClassnameIs( member->pev, "monster_human_medic_ally" ) ? TEAM_FLAG_MEDIC : 0;
		entry.flags |= ( member->m_iOrder & 3 ) << 2;
		if( member->HasTurrets( ))
			entry.flags |= TEAM_FLAG_ENGINEER | ( member->AutoTurret() ? TEAM_FLAG_AUTO : 0 );
		entry.extra = Q_min( member->RevivesLeft(), 255 );
		if( member->IsDown( ))
		{
			entry.flags |= TEAM_FLAG_DOWN;
			entry.health = 0;
			entry.extra = bound( 0, (int)member->DownTimeLeft(), 255 );
		}
		entry.turrets = TurretTimer_Left( member );
		team.push_back( entry );
	}

	std::string state = visible ? "+" : "-";
	for( const team_entry_t &entry : team )
	{
		state += std::to_string( entry.entity ) + entry.name + ':' + std::to_string( entry.health ) + ':' + std::to_string( entry.flags ) + ':' + std::to_string( entry.extra );
		// in steps, the bar need not move with every call
		for( int left : entry.turrets )
			state += '|' + std::to_string( left / 2 );
		state += ';';
	}
	if( state == m_sTeamSent )
		return;
	m_sTeamSent = state;

	MESSAGE_BEGIN( MSG_ONE, gmsgTeamStatus, NULL, pev );
		WRITE_BYTE( visible );
		WRITE_BYTE( team.size( ));
		for( const team_entry_t &entry : team )
		{
			WRITE_SHORT( entry.entity );
			WRITE_STRING( entry.name.c_str( ));
			WRITE_BYTE( entry.health );
			WRITE_BYTE( entry.flags );
			WRITE_BYTE( entry.extra );
			WRITE_BYTE( entry.turrets.size( ));
			for( int left : entry.turrets )
				WRITE_BYTE( left );
		}
	MESSAGE_END();
}

/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "gamerules.h"
#include "shake.h"
#include "talkmonster.h"
#include "ai_hybrid.h"
#include "team.h"

#define TEAM_FAIL_DELAY	5.0f	// seconds until the save is loaded

class CTeamFail : public CPointEntity
{
	DECLARE_CLASS( CTeamFail, CPointEntity );
public:
	void Think( void ) override { SERVER_COMMAND( "reload\n" ); }
};

LINK_ENTITY_TO_CLASS( team_fail, CTeamFail );

void Team_Failed( CBaseMonster *member )
{
	if( g_pGameRules->IsMultiplayer() || UTIL_FindEntityByClassname( NULL, "team_fail" ))
		return;

	if( UTIL_FindEntityByTargetname( NULL, "game_teamdie" ))
	{
		UTIL_FireTargets( "game_teamdie", member, member, USE_TOGGLE, 0 );
		return;
	}

	CBaseEntity *fail = CBaseEntity::Create( "team_fail", member->GetAbsOrigin(), g_vecZero );
	if( !fail )
		return;
	fail->pev->nextthink = gpGlobals->time + TEAM_FAIL_DELAY;

	hudtextparms_t text = {};
	text.x = -1.0f;
	text.y = 0.4f;
	text.r1 = 255;
	text.g1 = 60;
	text.b1 = 40;
	text.fadeinTime = 0.5f;
	text.holdTime = TEAM_FAIL_DELAY;
	text.channel = 1;
	UTIL_HudMessageAll( text, "Mission failed\nA member of your team has died" );
	UTIL_ScreenFadeAll( g_vecZero, TEAM_FAIL_DELAY - 1.0f, TEAM_FAIL_DELAY, 200, FFADE_OUT );
}

static CTalkMonster *Team_Talker( CBaseEntity *entity )
{
	CBaseMonster *monster = entity ? entity->MyMonsterPointer() : NULL;
	return monster ? monster->MyTalkMonsterPointer() : NULL;
}

bool Team_Member( CBaseEntity *entity )
{
	CTalkMonster *member = Team_Talker( entity );
	return member && member->IsTeammate() && ( AI_Setting( AI_EXT_TEAM ) > 0 || AI_Setting( AI_EXT_FAIL ));
}

void Team_Rescue( CBaseMonster *captor, CBaseEntity *victim )
{
	for( int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities; i++ )
	{
		edict_t *edict = INDEXENT( i );
		if( !edict || edict->free || !FBitSet( edict->v.flags, FL_MONSTER ))
			continue;

		CTalkMonster *member = Team_Talker( CBaseEntity::Instance( edict ));
		if( !member || member == victim || !member->IsTeammate() || !member->IsAlive() || member->IsDown() || member->m_pCine
			|| (CBaseEntity *)member->m_hEnemy == captor || member->m_MonsterState == MONSTERSTATE_PRONE )
			continue;
		member->m_hEnemy = captor;
		member->m_vecEnemyLKP = captor->GetAbsOrigin();
		member->m_IdealMonsterState = MONSTERSTATE_COMBAT;
		member->SetConditions( bits_COND_NEW_ENEMY );
		member->RouteClear();
		member->ClearSchedule();
	}
}

bool Team_Rescuing( CBaseMonster *member )
{
	// only a barnacle which holds a teammate has the flag
	CBaseEntity *enemy = member->m_hEnemy;
	return enemy && FClassnameIs( enemy->pev, "monster_barnacle" ) && FBitSet( enemy->pev->flags, FL_MONSTER );
}

void Team_Rescued( CBaseMonster *captor )
{
	for( int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities; i++ )
	{
		edict_t *edict = INDEXENT( i );
		if( !edict || edict->free || !FBitSet( edict->v.flags, FL_MONSTER ))
			continue;

		CTalkMonster *member = Team_Talker( CBaseEntity::Instance( edict ));
		if( !member || (CBaseEntity *)member->m_hEnemy != captor )
			continue;
		member->m_hEnemy = NULL;
		member->m_IdealMonsterState = MONSTERSTATE_ALERT;
		member->ClearSchedule();
	}
}

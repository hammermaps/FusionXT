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

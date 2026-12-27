// Copyright (C) 2026 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "coop_gamerules.h"
#include "game.h"

BOOL CHalfLifeCoop::FPlayerCanTakeDamage( CBasePlayer *pPlayer, CBaseEntity *pAttacker )
{
	if( pAttacker && pAttacker != pPlayer && pAttacker->IsPlayer() && friendlyfire.value == 0 )
		return FALSE;
	return TRUE;
}

int CHalfLifeCoop::PlayerRelationship( CBaseEntity *pPlayer, CBaseEntity *pTarget )
{
	return pTarget && pTarget->IsPlayer() ? GR_TEAMMATE : GR_NOTTEAMMATE;
}

void CHalfLifeCoop::PlayerKilled( CBasePlayer *pVictim, entvars_t *pKiller, entvars_t *pInflictor )
{
	CHalfLifeMultiplay::PlayerKilled( pVictim, pKiller, pInflictor );
	UTIL_FireTargets( UTIL_VarArgs( "decay_player%i_dead", pVictim->entindex( )), pVictim, pVictim, USE_TOGGLE, 1.0f );
}

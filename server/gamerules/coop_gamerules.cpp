// Copyright (C) 2026 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "coop_gamerules.h"
#include "game.h"
#include "coop.h"
#include "map_config.h"
#include "weapons.h"

BOOL CHalfLifeCoop::FPlayerCanTakeDamage( CBasePlayer *pPlayer, CBaseEntity *pAttacker )
{
	if( pAttacker && pAttacker != pPlayer && pAttacker->IsPlayer() && friendlyfire.value == 0 )
		return FALSE;
	return TRUE;
}

void CHalfLifeCoop::Think( void )
{
	CHalfLifeMultiplay::Think();
	Coop_Think();
}

void CHalfLifeCoop::PlayerSpawn( CBasePlayer *pPlayer )
{
	Coop_GiveNotes( pPlayer );

	if( Coop_RestoreEquipment( pPlayer ))
		return;

	// the file says all of it, also whether there is a suit
	if( !MapConfig_ApplyFile( pPlayer ))
		CHalfLifeMultiplay::PlayerSpawn( pPlayer );
}

edict_t *CHalfLifeCoop::GetPlayerSpawnSpot( CBasePlayer *pPlayer )
{
	// not the start of the map, which would also remove whoever stands there
	edict_t *checkpoint = Coop_SpawnAtCheckpoint( pPlayer );
	return checkpoint ? checkpoint : CHalfLifeMultiplay::GetPlayerSpawnSpot( pPlayer );
}

BOOL CHalfLifeCoop::FPlayerCanRespawn( CBasePlayer *pPlayer )
{
	return !Coop_Survival();
}

int CHalfLifeCoop::DeadPlayerWeapons( CBasePlayer *pPlayer )
{
	return Coop_KeepsOnDeath() ? GR_PLR_DROP_GUN_NO : CHalfLifeMultiplay::DeadPlayerWeapons( pPlayer );
}

int CHalfLifeCoop::DeadPlayerAmmo( CBasePlayer *pPlayer )
{
	return Coop_KeepsOnDeath() ? GR_PLR_DROP_AMMO_NO : CHalfLifeMultiplay::DeadPlayerAmmo( pPlayer );
}

void CHalfLifeCoop::InitHUD( CBasePlayer *pPlayer )
{
	CHalfLifeMultiplay::InitHUD( pPlayer );
	Coop_PlayerJoined( pPlayer );
}

int CHalfLifeCoop::PlayerRelationship( CBaseEntity *pPlayer, CBaseEntity *pTarget )
{
	return pTarget && pTarget->IsPlayer() ? GR_TEAMMATE : GR_NOTTEAMMATE;
}

void CHalfLifeCoop::PlayerKilled( CBasePlayer *pVictim, entvars_t *pKiller, entvars_t *pInflictor )
{
	Coop_PlayerDied( pVictim );
	CHalfLifeMultiplay::PlayerKilled( pVictim, pKiller, pInflictor );
	UTIL_FireTargets( UTIL_VarArgs( "decay_player%i_dead", pVictim->entindex( )), pVictim, pVictim, USE_TOGGLE, 1.0f );
}

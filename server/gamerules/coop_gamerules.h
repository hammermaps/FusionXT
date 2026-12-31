// Copyright (C) 2026 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Rules of a cooperative game: those of multiplayer, but the players fight on the same side against the monsters.

#pragma once
#include "gamerules.h"

class CHalfLifeCoop : public CHalfLifeMultiplay
{
public:
	BOOL IsDeathmatch( void ) override { return FALSE; }
	BOOL IsCoOp( void ) override { return TRUE; }
	BOOL FAllowMonsters( void ) override { return TRUE; }
	BOOL FPlayerCanTakeDamage( CBasePlayer *pPlayer, CBaseEntity *pAttacker ) override;
	void Think( void ) override;
	// what was carried over from the last level, else maps/<map>.cfg or coop_loadout.cfg, else that of multiplayer
	void PlayerSpawn( CBasePlayer *pPlayer ) override;
	edict_t *GetPlayerSpawnSpot( CBasePlayer *pPlayer ) override;
	BOOL FPlayerCanRespawn( CBasePlayer *pPlayer ) override;
	int DeadPlayerWeapons( CBasePlayer *pPlayer ) override;
	int DeadPlayerAmmo( CBasePlayer *pPlayer ) override;
	void InitHUD( CBasePlayer *pPlayer ) override;
	int PlayerRelationship( CBaseEntity *pPlayer, CBaseEntity *pTarget ) override;
	// fires decay_player1_dead or decay_player2_dead, as Half-Life: Decay does
	void PlayerKilled( CBasePlayer *pVictim, entvars_t *pKiller, entvars_t *pInflictor ) override;
};

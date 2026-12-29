/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

class CBasePlayer;

// The way of a player: where he stood, ducked and jumped. Followers who have
// lost him walk it.
// a train or lift on its way: pev->velocity is what its movement is made of
inline bool IsMovingGround( CBaseEntity *ground )
{
	return ground->pev->velocity != g_vecZero;
}

void AI_RecordTrail( CBasePlayer *player );

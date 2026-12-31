// Copyright (C) 2026 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Level changes of a cooperative game: the players meet at the exit, and take their equipment with them or
// get a new one on the next level.

#pragma once
#include "extdll.h"

class CBaseEntity;
class CBasePlayer;
class CChangeLevel;

void Coop_RegisterCvars();

// True if the level change has to wait for the other players. It is then made by Coop_Think.
// activator: who touched or used the trigger
bool Coop_HoldExit( CChangeLevel *trigger, CBaseEntity *activator, bool touched );
void Coop_Think();

// before the level is left. keep: -1 as the cvar says, 0 new equipment, 1 keep what the player has
void Coop_SaveEquipment( const char *nextMap, int keep );
// once per map, from ServerActivate
void Coop_MapStarted();
// for a player who appears on the map. False: nothing was carried over for them
bool Coop_RestoreEquipment( CBasePlayer *player );

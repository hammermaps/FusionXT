/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

class CBaseEntity;
class CBaseMonster;

// tripmines and charges laid by monsters, so their own side keeps away
void AI_RegisterTrap( CBaseEntity *trap );
void AI_ClearTraps( void );
bool AI_TrapInWay( CBaseMonster *monster, const Vector &start, const Vector &end );
// a passage or door around the monster, for a beam across it
bool AI_FindChoke( CBaseMonster *monster, const Vector &front, Vector &wall, Vector &normal, Vector &other );
bool AI_PlaceTripmine( CBaseMonster *monster, const Vector &front );
bool AI_PlaceSatchel( CBaseMonster *monster );
// the monster sets off its own charges near the enemy it sees, when no friend is there
void AI_WatchCharges( CBaseMonster *monster, const Vector &enemy );

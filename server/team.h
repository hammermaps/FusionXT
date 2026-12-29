/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

class CBaseMonster;

// ai_team_fail: a member of the team has died. An entity of the map with the
// name "game_teamdie" decides what happens, otherwise the last save is loaded.
void Team_Failed( CBaseMonster *member );
// one of the player's team, with the team switched on
bool Team_Member( CBaseEntity *entity );
// shooting a teammate free: its captor is the enemy, the one who hangs in the way
// is not harmed by the team
bool Team_Rescuing( CBaseMonster *member );
// the captor is gone: it is nobody's enemy any more
void Team_Rescued( CBaseMonster *captor );
// the others of the team take the captor as their enemy
void Team_Rescue( CBaseMonster *captor, CBaseEntity *victim );

// orders of the player, monsters/talk_orders.cpp
void Team_Order( class CBasePlayer *player, int order, int only, const Vector &spot );

/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

class CBaseMonster;

// ai_team_fail: a member of the team has died. An entity of the map with the
// name "game_teamdie" decides what happens, otherwise the last save is loaded.
void Team_Failed( CBaseMonster *member );

// orders of the player, monsters/talk_orders.cpp
void Team_Order( class CBasePlayer *player, int order, int only, const Vector &spot );

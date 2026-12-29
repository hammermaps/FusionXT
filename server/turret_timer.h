/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

#include <vector>

// the turret of an engineer blows up after so many seconds, the client shows the rest as a bar
void TurretTimer_Start( CBaseMonster *turret, float seconds, CBaseEntity *builder );

// what is left of the turrets of a builder in percent, for the team display
std::vector<int> TurretTimer_Left( CBaseEntity *builder );

// the standing turret of a builder, NULL if it has none
CBaseEntity *TurretTimer_Find( CBaseEntity *builder );

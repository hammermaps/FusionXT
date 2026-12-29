/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

// the health of the team at the top of the screen
void TeamHud_Init( void );
void TeamHud_Reset( void );
void TeamHud_Draw( float timeDelta );
int TeamHud_Height( void );	// space it takes, 0 without a team

// choosing a member for an order: the cards are numbered and the chosen one stands out
void TeamHud_Choose( bool choosing, int entity );	// entity 0: the whole team
int TeamHud_Count( void );
int TeamHud_Entity( int member );
const char *TeamHud_Name( int member );
// of one member: 0: cannot build turrets, 1: only on request, 2: also on its own
int TeamHud_Turrets( int entity );
bool TeamHud_TurretStands( int entity );

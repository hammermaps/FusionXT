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

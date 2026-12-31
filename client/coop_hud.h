/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

// how many players of a cooperative game are at the exit, and whom a dead one is watching
void CoopHud_Init( void );
void CoopHud_Reset( void );
void CoopHud_Draw( float frameTime );
// a dead player who looks at a living one: the mouse still turns the view
bool CoopHud_IsWatching( void );

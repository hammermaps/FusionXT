/*
 * The keypad of func_keypad: digits by keyboard, or by a cursor which the mouse moves.
 * Copyright (C) 2026 PrimeXT contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

void KeypadHud_Init( void );
void KeypadHud_Reset( void );
void KeypadHud_Draw( float timeDelta );
bool KeypadHud_Key( int down, int key, const char *binding );
// while open the mouse moves the cursor instead of the view
void KeypadHud_Input( void );

/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

class CBasePlayer;

// the client command "keypad <entity> <code>"
void Keypad_Enter( CBasePlayer *pPlayer, int entity, const char *code );
// the code of these keypads has been found, for example in a note
void Keypad_Reveal( const char *targetname );

/*
 * The pages of game_note and func_note: a picture of paper with text on it, from scripts/notes.json
 * and maps/<map>_notes.json.
 * Copyright (C) 2026 PrimeXT contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

void NoteHud_Init( void );
void NoteHud_Reset( void );
void NoteHud_Draw( void );
bool NoteHud_Key( int down, int key, const char *binding );

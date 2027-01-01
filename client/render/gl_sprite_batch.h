/*
gl_sprite_batch.h - sprite and particle quads of the translucent list, many in one draw call
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

class CTransEntry;

void SpriteBatch_Init( void );

// takes a quad of the list into the batch; false: the caller draws it itself
bool SpriteBatch_Add( const CTransEntry *entry );

// draws what was collected, has to come before anything else is drawn
void SpriteBatch_Flush( void );

// r_sprite_bench: many quads in front of the view and the time they take
void SpriteBench_AddToDrawList( void );
void SpriteBench_BeginDraw( void );
void SpriteBench_EndDraw( void );

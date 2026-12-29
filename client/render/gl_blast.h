/*
gl_blast.h - flash, shock wave and smoke of explosions
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "vector.h"

void Blast_Clear( void );
// scale: the one of the explosion sprite. True if the explosion is drawn here instead of the sprite.
bool Blast_Start( const Vector &origin, float scale );
// what the player feels: shaken view and blurred sight
void Blast_ApplyShake( Vector &origin, Vector &angles );
float Blast_Blur( void );	// 0 - 1
// a pressure wave without explosion (houndeye, gargantua, maps)
void Blast_Wave( const Vector &origin, float size );
// a hard blow on the player, scaled by r_blast_feel
void Blast_Blow( float strength );
// the ground shakes around a place, full at it and nothing at "range"
void Blast_Quake( const Vector &origin, float strength, float range, float length );
// muffles the world and plays sounds which come later, once per frame
void Blast_Think( void );
// true for the smoke sprite which follows an explosion that is drawn here
bool Blast_HidesSmoke( const struct cl_entity_s *entity );
// adds the quads of all running explosions to the transparent list of the view
void Blast_AddToDrawList( void );

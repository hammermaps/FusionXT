/*
gl_footprints.h - footprints in the snow
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/
#pragma once

void R_InitFootprints( void );
void Footprints_Clear( void );
// an entity which is in this frame, monsters leave prints as well
void Footprints_AddEntity( const struct cl_entity_s *entity );
// sets new prints under the players and adds all of them to the list of transparent things
void Footprints_AddToDrawList( void );

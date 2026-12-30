/*
foliage_trunks.h - solid stems of the plants the renderer scatters
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "vector.h"

void FoliageTrunks_Load( const char *map );	// after the models are precached
void FoliageTrunks_Frame( void );
void FoliageTrunks_Along( const Vector &start, const Vector &end );	// makes trunks on the way of a shot solid
bool FoliageTrunks_Blocks( const Vector &start, const Vector &end );	// a trunk hides the one point from the other

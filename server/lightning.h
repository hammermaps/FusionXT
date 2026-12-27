/*
lightning.h - strokes of lightning which hit the map
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "vector.h"

class CBaseEntity;

struct lightning_hit_t
{
	float	damage = 60.0f;			// at the spot, 0 = harmless
	float	damageRadius = 160.0f;
	float	fireTime = 8.0f;		// seconds the ground burns, 0 = no fire
	bool	scorch = true;
};

void Lightning_Precache( void );
// a stroke from top to ground, whatever is there
void Lightning_Strike( const Vector &ground, const Vector &top, const lightning_hit_t &hit );
// looks for a spot under open sky in this box around center, the high ones first; false if there is none
bool Lightning_StrikeArea( const Vector &center, const Vector &halfSize, float minDistance, const lightning_hit_t &hit );

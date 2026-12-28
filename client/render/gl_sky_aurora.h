/*
gl_sky_aurora.h - polar lights in front of the sky picture
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/
#pragma once

#include "render_api/renderer_types.h"

struct sky_aurora_state_t
{
	float	strength;	// 0 = nothing to draw
	float	yaw[2];		// direction in which the curtains stand
	float	height;		// z of the direction where they start
	float	time;		// drift of the curtains
	Vector	lower, upper;
};

void R_InitSkyAurora( void );
void R_SkyAuroraNewMap( void );
void R_SetSkyAurora( const sky_aurora_t &params );
// once per frame, before the sky is drawn
void R_SkyAuroraFrame( void );
const sky_aurora_state_t &R_SkyAuroraState( void );

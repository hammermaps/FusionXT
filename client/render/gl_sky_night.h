/*
gl_sky_night.h - stars, moon and shooting stars in front of the sky picture
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/
#pragma once

#include "render_api/renderer_types.h"

struct sky_night_state_t
{
	float	params[4];	// stars, milky way, turn of the sky, time of the twinkle
	float	moon[4];	// direction, brightness
	float	moonShape[2];	// radius as angle, phase
	float	meteorFrom[4];	// direction, age from 0 to 1
	float	meteorTo[4];	// direction, strength, 0 = none
};

void R_InitSkyNight( void );
void R_SkyNightNewMap( void );
void R_SetSkyNight( const sky_night_t &params );
// once per frame, before the sky is drawn
void R_SkyNightFrame( void );
const sky_night_state_t &R_SkyNightState( void );

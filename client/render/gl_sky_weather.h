/*
gl_sky_weather.h - heat lightning, rainbow and sandstorm wall in the sky
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/
#pragma once

#include "render_api/renderer_types.h"

struct sky_weather_state_t
{
	float	storm[4];	// direction of the sandstorm, rainbow, height of the sandstorm
	float	flash[4];	// direction of the flash, strength
	float	drift[4];	// billowing of the sand, shape of the flash
};

void R_InitSkyWeather( void );
void R_SkyWeatherNewMap( void );
void R_SetSkyWeather( const sky_weather_t &params );
// once per frame, before the sky is drawn
void R_SkyWeatherFrame( void );
const sky_weather_state_t &R_SkyWeatherState( void );

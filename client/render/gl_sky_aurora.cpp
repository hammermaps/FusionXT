/*
gl_sky_aurora.cpp - polar lights in front of the sky picture
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later

Set by env_aurora and drawn by the sky shader (forward/skybox_fp.glsl) behind
the clouds, so it needs no geometry and shows up in water too.
*/

#include "hud.h"
#include "utils.h"
#include "gl_local.h"
#include "gl_sky_aurora.h"
#include <cmath>

namespace
{
	struct Aurora
	{
		sky_aurora_t params = {};
		sky_aurora_state_t state = {};
		double last_time = 0.0, start_time = 0.0;
		bool started = false;
		float strength = 0.0f;
	} g_aurora;

	cvar_t *r_sky_aurora;
}

void R_InitSkyAurora( void )
{
	r_sky_aurora = CVAR_REGISTER( "r_sky_aurora", "1", FCVAR_ARCHIVE );
}

void R_SkyAuroraNewMap( void )
{
	g_aurora = Aurora();
}

void R_SetSkyAurora( const sky_aurora_t &params )
{
	// the look stays while the lights fade out
	if( params.active )
		g_aurora.params = params;
	else
	{
		g_aurora.params.active = false;
		g_aurora.params.fadeTime = params.fadeTime;
	}
}

void R_SkyAuroraFrame( void )
{
	sky_aurora_state_t &state = g_aurora.state;
	const sky_aurora_t &params = g_aurora.params;
	if( !g_aurora.started )
	{
		g_aurora.started = true;
		g_aurora.start_time = g_aurora.last_time = tr.time;
	}
	const float time = bound( 0.0f, float( tr.time - g_aurora.last_time ), 1.0f );
	g_aurora.last_time = tr.time;

	const float target = params.active ? params.strength : 0.0f;
	// no fading while the map comes up
	const float step = tr.time - g_aurora.start_time < 2.0f || params.fadeTime <= 0.0f ? 100.0f : time / params.fadeTime;
	g_aurora.strength = g_aurora.strength < target ? Q_min( g_aurora.strength + step, target ) : Q_max( g_aurora.strength - step, target );

	state.strength = CVAR_TO_BOOL( r_sky_aurora ) ? g_aurora.strength : 0.0f;
	state.yaw[0] = cosf( DEG2RAD( params.yaw ));
	state.yaw[1] = sinf( DEG2RAD( params.yaw ));
	state.height = sinf( DEG2RAD( bound( 0.0f, params.height, 60.0f )));
	state.time = fmodf( state.time + time * params.speed * 0.004f, 1.0f );
	state.lower = params.lower;
	state.upper = params.upper;
}

const sky_aurora_state_t &R_SkyAuroraState( void )
{
	return g_aurora.state;
}

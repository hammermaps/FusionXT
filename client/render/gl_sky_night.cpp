/*
gl_sky_night.cpp - stars, moon and shooting stars in front of the sky picture
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later

Set by env_nightsky and drawn by the sky shader (forward/skybox_fp.glsl) behind
the clouds, which hide the moon and the stars.
*/

#include "hud.h"
#include "utils.h"
#include "gl_local.h"
#include "gl_sky_night.h"
#include <cmath>

namespace
{
	struct Night
	{
		sky_night_t params = {};
		sky_night_state_t state = {};
		double last_time = 0.0, start_time = 0.0;
		double next_meteor = 0.0, meteor_start = 0.0;
		float duration = 1.0f, strength = 0.0f, turn = 0.0f, fade = 0.0f;
		bool started = false;
	} g_night;

	cvar_t *r_sky_night;

	// from one place of the upper sky some way down
	void StartMeteor( bool fireball )
	{
		sky_night_state_t &state = g_night.state;
		const float yaw = RANDOM_FLOAT( 0.0f, float( M_PI ) * 2.0f );
		const Vector from = Vector( cosf( yaw ), sinf( yaw ), RANDOM_FLOAT( 0.35f, 1.1f )).Normalize();
		const float side = yaw + ( RANDOM_LONG( 0, 1 ) ? 1.6f : -1.6f );
		const float length = fireball ? RANDOM_FLOAT( 0.45f, 0.7f ) : RANDOM_FLOAT( 0.12f, 0.35f );
		const Vector move = Vector( cosf( side ), sinf( side ), -RANDOM_FLOAT( 0.3f, 1.0f )).Normalize();
		const Vector to = ( from + move * length ).Normalize();
		for( int i = 0; i < 3; i++ )
		{
			state.meteorFrom[i] = from[i];
			state.meteorTo[i] = to[i];
		}
		g_night.meteor_start = tr.time;
		g_night.duration = fireball ? RANDOM_FLOAT( 1.6f, 2.5f ) : RANDOM_FLOAT( 0.35f, 0.8f );
		g_night.strength = fireball ? 4.0f : RANDOM_FLOAT( 0.5f, 1.0f );
	}
}

void R_InitSkyNight( void )
{
	r_sky_night = CVAR_REGISTER( "r_sky_night", "1", FCVAR_ARCHIVE );
}

void R_SkyNightNewMap( void )
{
	g_night = Night();
}

void R_SetSkyNight( const sky_night_t &params )
{
	// the look stays while the night fades out
	if( params.active )
		g_night.params = params;
	else
	{
		g_night.params.active = false;
		g_night.params.fadeTime = params.fadeTime;
	}
}

void R_SkyNightFrame( void )
{
	sky_night_state_t &state = g_night.state;
	const sky_night_t &params = g_night.params;
	if( !g_night.started )
	{
		g_night.started = true;
		g_night.start_time = g_night.last_time = tr.time;
	}
	const float time = bound( 0.0f, float( tr.time - g_night.last_time ), 1.0f );
	g_night.last_time = tr.time;

	const float target = params.active ? 1.0f : 0.0f;
	// no fading while the map comes up
	const float step = tr.time - g_night.start_time < 2.0f || params.fadeTime <= 0.0f ? 100.0f : time / params.fadeTime;
	g_night.fade = g_night.fade < target ? Q_min( g_night.fade + step, target ) : Q_max( g_night.fade - step, target );
	const float fade = CVAR_TO_BOOL( r_sky_night ) ? g_night.fade : 0.0f;

	g_night.turn = fmodf( g_night.turn + time * DEG2RAD( params.rotation ) / 60.0f, float( M_PI ) * 2.0f );
	state.params[0] = params.stars * fade;
	state.params[1] = params.milkyway * fade;
	state.params[2] = g_night.turn;
	state.params[3] = fmodf( float( tr.time ), 600.0f );

	const float yaw = DEG2RAD( params.moonYaw ), pitch = DEG2RAD( params.moonPitch );
	state.moon[0] = cosf( pitch ) * cosf( yaw );
	state.moon[1] = cosf( pitch ) * sinf( yaw );
	state.moon[2] = sinf( pitch );
	state.moon[3] = params.moon * fade;
	state.moonShape[0] = DEG2RAD( bound( 0.2f, params.moonSize, 30.0f )) * 0.5f;
	state.moonShape[1] = params.moonPhase;

	state.meteorTo[3] = 0.0f;
	if( fade <= 0.0f )
		return;
	if( params.meteors > 0.0f && tr.time >= g_night.next_meteor )
	{
		if( g_night.next_meteor > 0.0 )
			StartMeteor( RANDOM_FLOAT( 0.0f, 1.0f ) < params.fireballs );
		g_night.next_meteor = tr.time + 60.0f / params.meteors * RANDOM_FLOAT( 0.3f, 1.7f );
	}
	const float age = float( tr.time - g_night.meteor_start ) / g_night.duration;
	if( g_night.strength > 0.0f && age >= 0.0f && age < 1.0f )
	{
		state.meteorFrom[3] = age;
		state.meteorTo[3] = g_night.strength * fade;
	}
}

const sky_night_state_t &R_SkyNightState( void )
{
	return g_night.state;
}

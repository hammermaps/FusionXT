/*
gl_sky_weather.cpp - heat lightning, rainbow and sandstorm wall in the sky
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later

Set by env_skyweather and drawn by the sky shader (forward/skybox_fp.glsl) in front
of the clouds. All of it is far away: nothing of it reaches the map.
*/

#include "hud.h"
#include "utils.h"
#include "gl_local.h"
#include "gl_sky_weather.h"
#include "event_api.h"
#include <cmath>

namespace
{
	struct Weather
	{
		sky_weather_t params = {};
		sky_weather_state_t state = {};
		double last_time = 0.0, start_time = 0.0;
		double next_flash = 0.0, flash_start = 0.0, rumble_time = 0.0;
		float fade = 0.0f, drift = 0.0f;
		double gust_time = 0.0;
		int flashes = 0;
		bool started = false;
	} g_sky;

	cvar_t *r_sky_weather;

	// for the tests
	void PrintState( void )
	{
		float visibility;
		gEngfuncs.Con_Printf( "sky weather: %i flashes, rainbow %.2f, sandstorm %.2f, fog %.2f\n",
			g_sky.flashes, g_sky.state.storm[2], g_sky.state.storm[3], R_SandstormFog( visibility ));
	}

	void UpdateFlash( float fade )
	{
		const sky_weather_t &params = g_sky.params;
		sky_weather_state_t &state = g_sky.state;
		if( params.flashes > 0.0f && fade > 0.0f && tr.time >= g_sky.next_flash )
		{
			if( g_sky.next_flash > 0.0 )
			{
				const float yaw = DEG2RAD( params.yaw + RANDOM_FLOAT( -70.0f, 70.0f ));
				state.flash[0] = cosf( yaw );
				state.flash[1] = sinf( yaw );
				state.drift[1] = RANDOM_FLOAT( 0.0f, 1.0f );
				g_sky.flash_start = tr.time;
				g_sky.flashes++;
				// the sound comes long after the light
				if( params.rumble > 0.0f )
					g_sky.rumble_time = tr.time + RANDOM_FLOAT( 6.0f, 12.0f );
			}
			g_sky.next_flash = tr.time + 60.0f / params.flashes * RANDOM_FLOAT( 0.3f, 1.7f );
		}

		// two or three flickers in half a second
		const float age = float( tr.time - g_sky.flash_start );
		float strength = 0.0f;
		if( g_sky.flashes > 0 && age >= 0.0f && age < 0.6f )
			strength = ( 1.0f - age / 0.6f ) * ( 0.55f + 0.45f * cosf( age * ( 28.0f + 14.0f * state.drift[1] )));
		state.flash[3] = strength * fade;

		if( g_sky.rumble_time > 0.0 && tr.time >= g_sky.rumble_time )
		{
			g_sky.rumble_time = 0.0;
			const cl_entity_t *player = gEngfuncs.GetLocalPlayer();
			if( player )
				gEngfuncs.pEventAPI->EV_PlaySound( player->index, (float *)&tr.cached_vieworigin, CHAN_STATIC, "weather/thunder_far.wav",
					0.35f * params.rumble * fade, ATTN_NONE, 0, RANDOM_LONG( 65, 85 ));
		}
	}
}

namespace
{
	// the gusts of Half-Life are short and do not loop, one follows into the other
	void UpdateWind( void )
	{
		float visibility;
		const float storm = R_SandstormFog( visibility );
		const cl_entity_t *player = gEngfuncs.GetLocalPlayer();
		if( storm <= 0.0f || !player || tr.time < g_sky.gust_time )
			return;
		g_sky.gust_time = tr.time + RANDOM_FLOAT( 0.8f, 1.6f );

		// muffled inside of a building
		Vector start = tr.cached_vieworigin;
		Vector end = start + Vector( 0.0f, 0.0f, 16384.0f );
		pmtrace_t trace;
		gEngfuncs.pEventAPI->EV_SetTraceHull( 2 );
		gEngfuncs.pEventAPI->EV_PlayerTrace( start, end, PM_STUDIO_IGNORE, -1, &trace );
		const bool outside = POINT_CONTENTS( trace.endpos ) == CONTENTS_SKY;

		char sample[32];
		Q_snprintf( sample, sizeof( sample ), "ambience/des_wind%i.wav", RANDOM_LONG( 1, 3 ));
		gEngfuncs.pEventAPI->EV_PlaySound( player->index, start, CHAN_STATIC, sample,
			storm * ( outside ? 0.8f : 0.2f ), ATTN_NONE, 0, RANDOM_LONG( 75, 110 ));
	}
}

void R_InitSkyWeather( void )
{
	r_sky_weather = CVAR_REGISTER( "r_sky_weather", "1", FCVAR_ARCHIVE );
	ADD_COMMAND( "r_sky_weather_info", PrintState );
}

void R_SkyWeatherNewMap( void )
{
	g_sky = Weather();
}

void R_SetSkyWeather( const sky_weather_t &params )
{
	// the look stays while it fades out
	if( params.active )
		g_sky.params = params;
	else
	{
		g_sky.params.active = false;
		g_sky.params.fadeTime = params.fadeTime;
	}
}

void R_SkyWeatherFrame( void )
{
	sky_weather_state_t &state = g_sky.state;
	const sky_weather_t &params = g_sky.params;
	if( !g_sky.started )
	{
		g_sky.started = true;
		g_sky.start_time = g_sky.last_time = tr.time;
	}
	const float time = bound( 0.0f, float( tr.time - g_sky.last_time ), 1.0f );
	g_sky.last_time = tr.time;

	const float target = params.active ? 1.0f : 0.0f;
	// no fading while the map comes up
	const float step = tr.time - g_sky.start_time < 2.0f || params.fadeTime <= 0.0f ? 100.0f : time / params.fadeTime;
	g_sky.fade = g_sky.fade < target ? Q_min( g_sky.fade + step, target ) : Q_max( g_sky.fade - step, target );
	const float fade = CVAR_TO_BOOL( r_sky_weather ) ? g_sky.fade : 0.0f;

	g_sky.drift = fmodf( g_sky.drift + time * 0.012f, 1.0f );
	state.storm[0] = cosf( DEG2RAD( params.yaw ));
	state.storm[1] = sinf( DEG2RAD( params.yaw ));
	state.storm[2] = params.rainbow * fade;
	state.storm[3] = params.sandstorm * fade;
	state.drift[0] = g_sky.drift;
	UpdateFlash( fade );
	UpdateWind();
}

float R_SandstormFog( float &visibility )
{
	const sky_weather_t &params = g_sky.params;
	visibility = params.visibility;
	if( params.sandstorm <= 0.0f || params.visibility <= 0.0f )
		return 0.0f;
	// first the wall comes up on the horizon, then it arrives
	const float part = bound( 0.0f, ( g_sky.fade - 0.3f ) / 0.7f, 1.0f );
	return part * part * ( 3.0f - 2.0f * part );
}

const sky_weather_state_t &R_SkyWeatherState( void )
{
	return g_sky.state;
}

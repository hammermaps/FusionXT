/*
gl_footprints.cpp - footprints in the snow

The client sets them itself: a print after every step length a player has walked on snow
under the open sky. They point where the body faces, so walking backwards leaves them as
it should. The sole is drawn by the particle shader, no picture is needed.
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "gl_common.h"
#include "gl_local.h"
#include "gl_cvars.h"
#include "gl_footprints.h"
#include "gl_weather_surface.h"
#include "const.h"
#include "pm_defs.h"
#include "event_api.h"

static constexpr int MAX_PRINTS = 512;
static constexpr int MAX_WALKERS = 33;
static constexpr float STEP_LENGTH = 36.0f;
static constexpr float HALF_LENGTH = 7.5f;
static constexpr float HALF_WIDTH = 3.5f;
static constexpr float SIDE = 5.0f;		// from the middle of the body

struct print_t
{
	Vector	corners[4];
	float	start;
	float	alpha;
	bool	left;
};

struct walker_t
{
	Vector	last;
	bool	walking = false;
	bool	left = false;
};

static print_t	g_prints[MAX_PRINTS];
static int	g_count, g_next;
static walker_t	g_walkers[MAX_WALKERS];
static cvar_t	*r_footprints;
static cvar_t	*r_footprint_time;

void R_InitFootprints( void )
{
	r_footprints = CVAR_REGISTER( "r_footprints", "1", FCVAR_ARCHIVE );
	r_footprint_time = CVAR_REGISTER( "r_footprint_time", "60", FCVAR_ARCHIVE );
}

void Footprints_Clear( void )
{
	g_count = g_next = 0;
	for( walker_t &walker : g_walkers )
		walker = walker_t();
}

static void Walk( walker_t &walker, const Vector &origin, float yaw, float time )
{
	const float cover = R_WeatherSurfaceParams()[1];
	if( cover < 0.2f )
	{
		walker.walking = false;
		return;
	}

	// the ground below the feet, not while jumping or flying
	pmtrace_t trace;
	Vector end = origin - Vector( 0.0f, 0.0f, 64.0f );
	gEngfuncs.pEventAPI->EV_SetTraceHull( 2 );
	gEngfuncs.pEventAPI->EV_PlayerTrace( (float *)&origin, (float *)&end, PM_WORLD_ONLY, -1, &trace );
	const Vector ground = trace.endpos;
	if( trace.startsolid || trace.fraction == 1.0f || trace.plane.normal.z < 0.7f || origin.z - ground.z > 40.0f )
		return;

	Vector moved = ground - walker.last;
	moved.z = 0.0f;
	const float distance = moved.Length();
	if( !walker.walking || distance > 200.0f )
	{
		// appeared here or was moved: no print yet
		walker.walking = true;
		walker.last = ground;
		return;
	}
	if( distance < STEP_LENGTH )
		return;

	walker.last = ground;
	walker.left = !walker.left;

	// snow lies only where it has fallen
	if( R_WeatherHeightAt( ground.x, ground.y ) > ground.z + 8.0f )
		return;

	const Vector normal = trace.plane.normal;
	Vector forward = Vector( cosf( DEG2RAD( yaw )), sinf( DEG2RAD( yaw )), 0.0f );
	forward = ( forward - normal * DotProduct( forward, normal )).Normalize();
	const Vector right = CrossProduct( forward, normal ).Normalize();
	const Vector center = ground + normal * 0.4f + right * ( walker.left ? -SIDE : SIDE );

	print_t &print = g_prints[g_next];
	g_next = ( g_next + 1 ) % MAX_PRINTS;
	g_count = Q_min( g_count + 1, MAX_PRINTS );
	print.corners[0] = center - right * HALF_WIDTH + forward * HALF_LENGTH;
	print.corners[1] = center - right * HALF_WIDTH - forward * HALF_LENGTH;
	print.corners[2] = center + right * HALF_WIDTH - forward * HALF_LENGTH;
	print.corners[3] = center + right * HALF_WIDTH + forward * HALF_LENGTH;
	print.start = time;
	print.alpha = 0.7f * bound( 0.0f, cover, 1.0f );
	print.left = walker.left;
}

static void UpdateWalkers( float time )
{
	const cl_entity_t *local = GET_LOCAL_PLAYER();
	const int players = Q_min( gEngfuncs.GetMaxClients(), MAX_WALKERS - 1 );
	for( int i = 1; i <= players; i++ )
	{
		const cl_entity_t *player = GET_ENTITY( i );
		walker_t &walker = g_walkers[i];
		if( !player || !local || !player->model || player->curstate.messagenum != local->curstate.messagenum )
		{
			walker.walking = false;
			continue;
		}

		float yaw = player->angles[YAW];
		if( player == local )
		{
			Vector view;
			gEngfuncs.GetViewAngles( view );
			yaw = view[YAW];
		}
		Walk( walker, player->origin, yaw, time );
	}
}

void Footprints_AddToDrawList( void )
{
	if( !CVAR_TO_BOOL( r_footprints ))
		return;

	const float time = GET_CLIENT_TIME();
	const float lifetime = Q_max( r_footprint_time->value, 1.0f );
	UpdateWalkers( time );

	for( int i = 0; i < g_count; i++ )
	{
		const print_t &print = g_prints[i];
		const float age = ( time - print.start ) / lifetime;
		if( age < 0.0f || age >= 1.0f )
			continue;

		particle_quad_t quad;
		Vector absmin, absmax;
		ClearBounds( absmin, absmax );
		for( int j = 0; j < 4; j++ )
		{
			VectorCopy( print.corners[j], quad.verts[j] );
			AddPointToBounds( print.corners[j], absmin, absmax );
		}
		quad.shape = PARTICLE_FOOTPRINT;
		quad.age = age;
		quad.seed = print.left ? 0.0f : 1.0f;
		quad.soft = 0.0f;
		quad.uv[0] = quad.uv[1] = 0.0f, quad.uv[2] = quad.uv[3] = 1.0f;

		// the last third fades out; the scene is linear, so the colour is nearly black
		const float alpha = print.alpha * bound( 0.0f, ( 1.0f - age ) * 3.0f, 1.0f );
		CTransEntry entry;
		entry.SetRenderParticle( quad, Vector4D( 0.006f, 0.009f, 0.018f, alpha ), tr.whiteTexture, kRenderTransTexture );
		entry.ComputeViewDistance( absmin, absmax );
		RI->frame.trans_list.AddToTail( entry );
	}
}

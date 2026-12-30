/*
gl_footprints.cpp - footprints in the snow and on wet ground

The client sets them itself: a print after every step length a player or a monster has
walked on snow, or on ground which the rain has made wet, under the open sky. Wet prints are
fainter and dry soon. scripts/footprints.json says which models leave which. They point where the body faces, so walking backwards leaves them as
it should. The sole is drawn by the particle shader, no picture is needed.
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "gl_common.h"
#include "gl_local.h"
#include "gl_cvars.h"
#include "gl_footprints.h"
#include "gl_weather_surface.h"
#include "footprint_set.h"
#include "const.h"
#include "pm_defs.h"
#include "event_api.h"
#include <unordered_map>
#include <vector>

static constexpr int MAX_PRINTS = 1024;
static constexpr int MAX_WALKERS = 33;
static constexpr float HALF_LENGTH = 7.5f;
static constexpr float HALF_WIDTH = 3.5f;
static const char *FILE_NAME = "scripts/footprints.json";

struct print_t
{
	Vector	corners[4];
	float	start;
	float	alpha;
	float	life;		// share of r_footprint_time
	bool	left;
	int	shape;
};

struct walker_t
{
	Vector	last;
	bool	walking = false;
	bool	left = false;
	float	seen = 0.0f;
};

static print_t	g_prints[MAX_PRINTS];
static int	g_count, g_next;
static walker_t	g_walkers[MAX_WALKERS];
static std::unordered_map<int, walker_t> g_monsters;	// by the number of the entity
static std::vector<const cl_entity_t *> g_frame_monsters;
static footprints::FootprintSet g_feet;
static cvar_t	*r_footprints;
static cvar_t	*r_footprint_time;

static void LoadFile( void )
{
	int length = 0;
	byte *file = gEngfuncs.COM_LoadFile( (char *)FILE_NAME, 5, &length );
	if( !file )
		return;	// monsters leave no prints without it

	config::ErrorList errors;
	g_feet.Load( std::string_view( (const char *)file, length ), FILE_NAME, errors );
	gEngfuncs.COM_FreeFile( file );
	for( const std::string &message : errors.Messages( ))
		gEngfuncs.Con_Printf( "^1%s^7\n", message.c_str( ));
}

// how many prints are still to be seen, for the tests
static void PrintCount( void )
{
	const float time = GET_CLIENT_TIME();
	int seen[3] = {};
	for( int i = 0; i < g_count; i++ )
	{
		if( time - g_prints[i].start < r_footprint_time->value * g_prints[i].life )
			seen[bound( 0, g_prints[i].shape, 2 )]++;
	}
	gEngfuncs.Con_Printf( "footprints: %i boot, %i claw, %i paw\n", seen[0], seen[1], seen[2] );
}

void R_InitFootprints( void )
{
	ADD_COMMAND( "r_footprints_info", PrintCount );
	ADD_COMMAND( "r_footprints_reload", LoadFile );
	LoadFile();
	r_footprints = CVAR_REGISTER( "r_footprints", "1", FCVAR_ARCHIVE );
	r_footprint_time = CVAR_REGISTER( "r_footprint_time", "60", FCVAR_ARCHIVE );
}

void Footprints_Clear( void )
{
	g_count = g_next = 0;
	for( walker_t &walker : g_walkers )
		walker = walker_t();
	g_monsters.clear();
	g_frame_monsters.clear();
}

void Footprints_AddEntity( const cl_entity_t *entity )
{
	if( entity->model && entity->model->type == mod_studio && CVAR_TO_BOOL( r_footprints ))
		g_frame_monsters.push_back( entity );
}

// height: how far the origin may be above the ground
static void Walk( walker_t &walker, const Vector &origin, float height, const footprints::Foot &foot, float yaw, float time )
{
	const float cover = R_WeatherSurfaceParams()[1];
	const float wet = R_WeatherSurfaceParams()[0];
	const bool snow = cover >= 0.2f;
	if( !snow && wet < 0.3f )
	{
		walker.walking = false;
		return;
	}

	// the ground below the feet, not while jumping or flying
	pmtrace_t trace;
	Vector start = origin + Vector( 0.0f, 0.0f, 8.0f );
	Vector end = origin - Vector( 0.0f, 0.0f, height + 24.0f );
	gEngfuncs.pEventAPI->EV_SetTraceHull( 2 );
	gEngfuncs.pEventAPI->EV_PlayerTrace( (float *)&start, (float *)&end, PM_WORLD_ONLY, -1, &trace );
	const Vector ground = trace.endpos;
	if( trace.startsolid || trace.fraction == 1.0f || trace.plane.normal.z < 0.7f || origin.z - ground.z > height )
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
	if( distance < foot.stride )
		return;

	walker.last = ground;
	walker.left = !walker.left;

	// snow lies and rain falls only under the open sky
	if( R_WeatherHeightAt( ground.x, ground.y ) > ground.z + 8.0f )
		return;

	const Vector normal = trace.plane.normal;
	Vector forward = Vector( cosf( DEG2RAD( yaw )), sinf( DEG2RAD( yaw )), 0.0f );
	forward = ( forward - normal * DotProduct( forward, normal )).Normalize();
	const Vector right = CrossProduct( forward, normal ).Normalize();
	const Vector center = ground + normal * 0.4f + right * ( walker.left ? -foot.spread : foot.spread );
	const Vector along = forward * ( HALF_LENGTH * foot.size ), across = right * ( HALF_WIDTH * foot.size * ( foot.shape == footprints::SHAPE_BOOT ? 1.0f : 1.7f ));

	print_t &print = g_prints[g_next];
	g_next = ( g_next + 1 ) % MAX_PRINTS;
	g_count = Q_min( g_count + 1, MAX_PRINTS );
	print.corners[0] = center - across + along;
	print.corners[1] = center - across - along;
	print.corners[2] = center + across - along;
	print.corners[3] = center + across + along;
	print.shape = foot.shape;
	print.start = time;
	print.alpha = snow ? 0.7f * bound( 0.0f, cover, 1.0f ) : 0.4f * bound( 0.0f, wet, 1.0f );
	print.life = snow ? 1.0f : 0.25f;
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
		Walk( walker, player->origin, 40.0f, footprints::Foot(), yaw, time );
	}

	for( const cl_entity_t *monster : g_frame_monsters )
	{
		const footprints::Foot *foot = g_feet.Find( monster->model->name );
		if( !foot )
			continue;

		walker_t &walker = g_monsters[monster->index];
		if( time - walker.seen > 0.5f )
			walker.walking = false;	// it was out of sight
		walker.seen = time;
		Walk( walker, monster->origin, 12.0f, *foot, monster->angles[YAW], time );
	}
	g_frame_monsters.clear();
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
		const float age = ( time - print.start ) / ( lifetime * print.life );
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
		quad.seed = float( print.shape * 2 + ( print.left ? 0 : 1 ));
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

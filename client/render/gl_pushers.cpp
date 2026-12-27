/*
gl_pushers.cpp - players and monsters which push plants aside
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "hud.h"
#include "utils.h"
#include "const.h"
#include "com_model.h"
#include "gl_local.h"
#include "gl_cvars.h"
#include "gl_pushers.h"
#include <algorithm>
#include <vector>

#define PUSH_MARGIN		18.0f	// blades give way before the body reaches them

const float *R_GetPushers( void )
{
	static float values[MAX_PUSHERS][4];
	static int frame = -1;

	if( frame == tr.realframecount )
		return &values[0][0];
	frame = tr.realframecount;
	memset( values, 0, sizeof( values ));

	if( !CVAR_TO_BOOL( r_plant_push ))
		return &values[0][0];

	struct pusher_t
	{
		float distance;
		Vector feet;
		float radius;
	};
	std::vector<pusher_t> found;

	const Vector view = GetVieworg();
	const auto add = [&]( const cl_entity_t *entity )
	{
		const Vector size = entity->curstate.maxs - entity->curstate.mins;
		const float radius = Q_max( size.x, size.y ) * 0.5f;
		if( radius <= 0.0f )
			return;
		Vector feet = entity->origin;
		feet.z += entity->curstate.mins.z;
		found.push_back( { ( feet - view ).Length(), feet, radius + PUSH_MARGIN } );
	};

	// the own player is not drawn, but walks through the grass, too
	const cl_entity_t *local = gEngfuncs.GetLocalPlayer();
	if( local )
		add( local );

	for( int i = 0; i < tr.num_draw_entities; i++ )
	{
		const cl_entity_t *entity = tr.draw_entities[i];
		if( entity == local || !entity->model || entity->model->type != mod_studio )
			continue;
		if( entity->player || entity->curstate.movetype == MOVETYPE_STEP )
			add( entity );
	}

	std::sort( found.begin(), found.end(), []( const pusher_t &a, const pusher_t &b ) { return a.distance < b.distance; } );

	for( size_t i = 0; i < found.size() && i < MAX_PUSHERS; i++ )
	{
		values[i][0] = found[i].feet.x;
		values[i][1] = found[i].feet.y;
		values[i][2] = found[i].feet.z;
		values[i][3] = found[i].radius;
	}
	return &values[0][0];
}

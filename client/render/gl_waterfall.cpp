/*
gl_waterfall.cpp - water that falls from an edge, with spray and mist below
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later

Nothing is simulated. One buffer holds a grid of quads for the sheet of water and random
numbers for the spray and the mist, the vertex shader places them from the time.
*/
#include "gl_waterfall.h"
#include "gl_common.h"
#include "const.h"
#include "com_model.h"
#include "ref_params.h"
#include "gl_local.h"
#include "gl_shader.h"
#include "gl_cvars.h"
#include "gl_debug.h"
#include "gl_gpu_timer.h"
#include <map>
#include <random>
#include <vector>

namespace
{
	constexpr float GRAVITY = 800.0f;	// same value in env_waterfall.cpp
	constexpr float PERIOD = 64.0f;		// all movements repeat after this time, same value in waterfall_vp.glsl
	constexpr int COLUMNS = 24, ROWS = 48;
	constexpr int NUM_SPRAY = 600, NUM_MIST = 160;

	struct waterfall_vert_t
	{
		float	corner[4];	// across, down, kind, unused
		float	random[4];
	};

	struct Waterfall
	{
		waterfall_t	params = {};
		Vector	light = Vector( 1.0f, 1.0f, 1.0f );
		bool	lit = false;
	};

	std::map<int, Waterfall> g_waterfalls;
	GLuint g_vao, g_vbo;
	word g_shaders[2];	// [particles]

	void CreateBuffer( void )
	{
		std::mt19937 generator( 7 );
		std::uniform_real_distribution<float> random( 0.0f, 1.0f );
		std::vector<waterfall_vert_t> verts;
		static const float corners[4][2] = {{ 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 }};

		for( int row = 0; row < ROWS; ++row )
		{
			for( int column = 0; column < COLUMNS; ++column )
			{
				for( const auto &corner : corners )
					verts.push_back({{ ( column + corner[0] ) / COLUMNS, ( row + corner[1] ) / ROWS, 0.0f, 0.0f }, {}});
			}
		}
		// spray and mist: four corners with the same random numbers
		for( int i = 0; i < NUM_SPRAY + NUM_MIST; ++i )
		{
			const float values[4] = { random( generator ), random( generator ), random( generator ), random( generator ) };
			for( const auto &corner : corners )
			{
				verts.push_back({{ corner[0] * 2.0f - 1.0f, corner[1] * 2.0f - 1.0f, i < NUM_SPRAY ? 1.0f : 2.0f, 0.0f },
					{ values[0], values[1], values[2], values[3] }});
			}
		}

		pglGenVertexArrays( 1, &g_vao );
		pglGenBuffersARB( 1, &g_vbo );
		pglBindVertexArray( g_vao );
		pglBindBufferARB( GL_ARRAY_BUFFER_ARB, g_vbo );
		pglBufferDataARB( GL_ARRAY_BUFFER_ARB, verts.size() * sizeof( waterfall_vert_t ), verts.data(), GL_STATIC_DRAW_ARB );
		pglVertexAttribPointerARB( ATTR_INDEX_POSITION, 4, GL_FLOAT, GL_FALSE, sizeof( waterfall_vert_t ), (void *)offsetof( waterfall_vert_t, corner ));
		pglEnableVertexAttribArrayARB( ATTR_INDEX_POSITION );
		pglVertexAttribPointerARB( ATTR_INDEX_NORMAL, 4, GL_FLOAT, GL_FALSE, sizeof( waterfall_vert_t ), (void *)offsetof( waterfall_vert_t, random ));
		pglEnableVertexAttribArrayARB( ATTR_INDEX_NORMAL );
		pglBindVertexArray( GL_FALSE );
		pglBindBufferARB( GL_ARRAY_BUFFER_ARB, 0 );
	}

	word FindShader( bool particles )
	{
		word &shader = g_shaders[particles];
		// the handles are void after a change of the shaders
		if( shader && !glsl_programs[shader].handle )
			shader = 0;
		if( !shader )
		{
			char options[MAX_OPTIONS_LENGTH] = {};
			if( particles ) GL_AddShaderDirective( options, "WATERFALL_PARTICLES" );
			shader = GL_FindShader( "common/waterfall", "common/waterfall", "common/waterfall", options );
		}
		return shader;
	}

	// what arrives at a point from all sides, water takes it all
	Vector LightAt( const Vector &point )
	{
		mstudiolight_t light;
		R_LightForStudio( point, &light, true );
		R_FinishStudioLight( &light );
		Vector color = light.direct;
		for( const Vector &side : light.ambient )
			color += side * ( 1.0f / 6.0f );
		for( int i = 0; i < 3; i++ )
			color[i] = bound( 0.03f, color[i], 2.0f );
		return color;
	}

	// a shader which did not compile is not bound
	bool Use( word shader )
	{
		GL_BindShader( &glsl_programs[shader] );
		return RI->currentshader == &glsl_programs[shader];
	}

	void Draw( const Waterfall &fall, const float (&values)[4][4], int first, int quads )
	{
		glsl_program_t *shader = RI->currentshader;
		for( int i = 0; i < shader->numUniforms; i++ )
		{
			uniform_t *u = &shader->uniforms[i];
			switch( u->type )
			{
			case UT_WATERFALLPARAMS:
				u->SetValue( values, 4 );
				break;
			case UT_VIEWORIGIN:
				u->SetValue( GetVieworg().x, GetVieworg().y, GetVieworg().z );
				break;
			case UT_FOGPARAMS:
				u->SetValue( tr.fogColor[0], tr.fogColor[1], tr.fogColor[2], tr.fogDensity );
				break;
			case UT_FOGRANGE:
				u->SetValue( tr.fogStart, tr.fogHeight );
				break;
			default:
				ALERT( at_error, "%s: unhandled uniform %s\n", shader->name, u->name );
				break;
			}
		}
		pglDrawArrays( GL_QUADS, first * 4, quads * 4 );
		r_stats.c_total_tris += quads * 2;
		r_stats.num_flushes_total++;
	}
}

void R_WaterfallsNewMap( void )
{
	g_waterfalls.clear();
}

void R_SetWaterfall( const waterfall_t &params )
{
	if( !params.active )
	{
		g_waterfalls.erase( params.key );
		return;
	}
	Waterfall &fall = g_waterfalls[params.key];
	fall.params = params;
	fall.lit = false;
}

void R_DrawWaterfalls( void )
{
	if( g_waterfalls.empty() || !RP_NORMALPASS( ))
		return;

	CGpuTimerScope gpuTimer( "waterfalls" );
	if( !g_vao )
		CreateBuffer();

	const word sheet = FindShader( false ), particles = FindShader( true );
	if( !sheet || !particles )
		return;

	GL_Blend( GL_TRUE );
	pglBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
	GL_DepthMask( GL_FALSE );
	GL_DepthTest( GL_TRUE );
	GL_AlphaTest( GL_FALSE );
	GL_Cull( GL_NONE );
	pglBindVertexArray( g_vao );

	for( auto &item : g_waterfalls )
	{
		Waterfall &fall = item.second;
		const waterfall_t &params = fall.params;

		Vector forward, right;
		AngleVectors( Vector( 0.0f, params.yaw, 0.0f ), forward, right, nullptr );
		const float time = sqrtf( 2.0f * params.drop / GRAVITY );
		const Vector landing = params.origin + forward * ( params.speed * time ) - Vector( 0.0f, 0.0f, params.drop );

		// everything lies in this box
		const float reach = params.width * 0.75f + params.speed * time + 128.0f;
		const Vector mins = params.origin - Vector( reach, reach, params.drop + 16.0f );
		const Vector maxs = params.origin + Vector( reach, reach, 128.0f );
		if( R_CullBox( mins, maxs ))
			continue;

		if( !fall.lit )
		{
			fall.light = ( LightAt( params.origin + forward * 16.0f ) + LightAt( landing + Vector( 0.0f, 0.0f, 24.0f ))) * 0.5f;
			fall.lit = true;
		}

		const Vector color = params.color * fall.light;
		const float values[4][4] = {
			{ params.origin.x, params.origin.y, params.origin.z, float( fmod( tr.time, PERIOD )) },
			{ forward.x, forward.y, params.width, params.drop },
			{ params.speed, params.density, params.mist, 0.0f },
			{ color.x, color.y, color.z, 0.0f },
		};

		if( Use( sheet ))
			Draw( fall, values, 0, COLUMNS * ROWS );

		// narrow ones need fewer
		const float share = bound( 0.15f, params.width / 256.0f, 1.0f ) * params.density;
		if( !Use( particles ))
			continue;
		Draw( fall, values, COLUMNS * ROWS, int( NUM_SPRAY * share ));
		if( params.mist > 0.0f )
			Draw( fall, values, COLUMNS * ROWS + NUM_SPRAY, int( NUM_MIST * share * Q_min( params.mist, 1.0f )));
	}

	pglBindVertexArray( GL_FALSE );
	GL_CleanupAllTextureUnits();
	GL_BindShader( NULL );
	GL_Cull( GL_FRONT );
	GL_Blend( GL_FALSE );
	GL_DepthMask( GL_TRUE );
}

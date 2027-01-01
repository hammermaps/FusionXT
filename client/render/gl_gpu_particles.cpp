/*
gl_gpu_particles.cpp - sparks simulated on the graphics card
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "gl_local.h"
#include "utils.h"
#include "gl_gpu_particles.h"
#include "gl_compute.h"
#include "gl_cvars.h"
#include "gl_shader.h"
#include "gl_gpu_timer.h"
#include "gl_debug.h"
#include <vector>

namespace
{
	constexpr int MAX_SPARKS = 16384;
	constexpr float LONGEST_LIFE = 2.0f;

	// Particle of glsl/compute/spark_*.glsl (std430)
	struct spark_t
	{
		float	position[4];	// w: time left
		float	velocity[4];	// w: whole life
		float	color[4];	// w: width
		float	motion[4];	// gravity, 1 = cools down to red
	};

	struct particles_t
	{
		GLuint			update, draw, vao, buffer;
		int			next;		// the ring: the oldest spark gives way
		int			used;		// slots which were written since all were dead
		double			alive;		// until this time something is flying
		std::vector<spark_t>	pending;
		bool			loaded;
	};

	particles_t g_sparks;

	bool Prepare( void )
	{
		if( !g_sparks.loaded )
		{
			g_sparks.loaded = true;	// a broken shader is reported once
			g_sparks.update = GL_LoadComputeProgram( "glsl/compute/spark_update_cs.glsl" );
			g_sparks.draw = GL_LoadPlainProgram( "glsl/compute/spark_vp.glsl", "glsl/compute/spark_fp.glsl" );
			pglGenVertexArrays( 1, &g_sparks.vao );
			pglGenBuffersARB( 1, &g_sparks.buffer );

			const std::vector<spark_t> empty( MAX_SPARKS, spark_t{} );
			pglBindBufferARB( GL_SHADER_STORAGE_BUFFER, g_sparks.buffer );
			pglBufferDataARB( GL_SHADER_STORAGE_BUFFER, MAX_SPARKS * sizeof( spark_t ), empty.data(), GL_DYNAMIC_DRAW_ARB );
			pglBindBufferARB( GL_SHADER_STORAGE_BUFFER, 0 );
		}
		return g_sparks.update && g_sparks.draw;
	}

	void Upload( void )
	{
		if( g_sparks.pending.empty( ))
			return;

		const int count = (int)g_sparks.pending.size();
		const int first = Q_min( count, MAX_SPARKS - g_sparks.next );

		pglBindBufferARB( GL_SHADER_STORAGE_BUFFER, g_sparks.buffer );
		pglBufferSubDataARB( GL_SHADER_STORAGE_BUFFER, g_sparks.next * sizeof( spark_t ), first * sizeof( spark_t ), g_sparks.pending.data( ));
		if( count > first )
			pglBufferSubDataARB( GL_SHADER_STORAGE_BUFFER, 0, ( count - first ) * sizeof( spark_t ), g_sparks.pending.data() + first );
		pglBindBufferARB( GL_SHADER_STORAGE_BUFFER, 0 );

		g_sparks.used = Q_min( Q_max( g_sparks.used, g_sparks.next + count ), MAX_SPARKS );
		g_sparks.next = ( g_sparks.next + count ) % MAX_SPARKS;
		g_sparks.pending.clear();
	}

	// camera of the view, the programs compute their positions themselves
	void SetCamera( void )
	{
		const Vector origin = GetVieworg(), forward = GetVForward(), right = GetVRight(), up = GetVUp();
		pglUniform4fARB( 0, origin.x, origin.y, origin.z, Z_NEAR );
		pglUniform4fARB( 1, forward.x, forward.y, forward.z, RI->view.farClip );
		pglUniform4fARB( 2, right.x, right.y, right.z, tan( DEG2RAD( RI->view.fov_x * 0.5f )));
		pglUniform4fARB( 3, up.x, up.y, up.z, tan( DEG2RAD( RI->view.fov_y * 0.5f )));
	}

	bool Flying( void )
	{
		return tr.time < g_sparks.alive && tr.time > g_sparks.alive - LONGEST_LIFE - 1.0;
	}
}

bool R_GpuParticlesEnabled( void )
{
	return CVAR_TO_BOOL( r_gpu_particles ) && GL_Support( R_COMPUTE_SHADER );
}

void R_EmitGpuSparks( const spark_burst_t &burst )
{
	if( !R_GpuParticlesEnabled( ))
		return;

	const int count = Q_min( burst.count, MAX_SPARKS - (int)g_sparks.pending.size( ));
	// all are dead: start at the front again, so only few slots have to be moved and drawn
	if( g_sparks.pending.empty() && !Flying( ))
		g_sparks.next = g_sparks.used = 0;

	const bool hot = burst.color == g_vecZero;

	for( int i = 0; i < count; i++ )
	{
		spark_t spark = {};
		Vector direction( RANDOM_FLOAT( -1.0f, 1.0f ), RANDOM_FLOAT( -1.0f, 1.0f ), RANDOM_FLOAT( -1.0f, 1.0f ));
		direction = ( burst.normal * burst.focus + direction ).Normalize();
		const Vector velocity = direction * ( burst.speed * RANDOM_FLOAT( 0.35f, 1.6f ));
		const Vector start = burst.origin + burst.normal * 2.0f;
		const float life = Q_min( burst.life, LONGEST_LIFE ) * RANDOM_FLOAT( 0.25f, 1.0f );
		const float heat = RANDOM_FLOAT( 0.0f, 1.0f );
		const Vector color = hot ? Vector( 3.0f, 1.2f + heat * 1.2f, 0.3f + heat * 0.7f ) : burst.color * ( 2.0f + heat );

		VectorCopy( start, spark.position );
		spark.position[3] = life;
		VectorCopy( velocity, spark.velocity );
		spark.velocity[3] = life;
		VectorCopy( color, spark.color );
		spark.color[3] = RANDOM_FLOAT( 0.25f, 0.55f ) * burst.width;
		spark.motion[0] = burst.gravity;
		spark.motion[1] = hot ? 1.0f : 0.0f;
		g_sparks.pending.push_back( spark );
	}

	if( count > 0 )
		g_sparks.alive = tr.time + LONGEST_LIFE;
}

void R_EmitGpuSparks( const Vector &origin, const Vector &normal, int count, float speed )
{
	spark_burst_t burst;
	burst.origin = origin;
	burst.normal = normal;
	burst.count = count;
	burst.speed = speed;
	R_EmitGpuSparks( burst );
}

void R_UpdateGpuParticles( void )
{
	// only the player's view moves them
	if( !RP_NORMALPASS() || !Flying() || !R_GpuParticlesEnabled() || !Prepare( ))
		return;

	CGpuTimerScope gpuTimer( "sparks" );
	GL_DEBUG_SCOPE();

	Upload();

	if( tr.frametime <= 0.0 )
		return;	// paused

	GL_BindShader( NULL );	// the cache of the renderer doesn't know the programs used here
	R_CopySceneDepth();
	GL_Bind( GL_TEXTURE0, tr.screen_depth );

	pglUseProgram( g_sparks.update );
	SetCamera();
	pglUniform4fARB( 4, Q_min( (float)tr.frametime, 0.05f ), 0.0f, 0.0f, 0.0f );	// step
	pglBindBufferBase( GL_SHADER_STORAGE_BUFFER, 0, g_sparks.buffer );
	pglDispatchCompute(( g_sparks.used + 63 ) / 64, 1, 1 );
	pglMemoryBarrier( GL_SHADER_STORAGE_BARRIER_BIT );
	pglUseProgram( 0 );
	GL_Bind( GL_TEXTURE0, TextureHandle::Null( ));
}

void R_DrawGpuParticles( void )
{
	if( !RP_NORMALPASS() || !Flying() || !R_GpuParticlesEnabled() || !Prepare( ))
		return;

	CGpuTimerScope gpuTimer( "sparks" );
	GL_DEBUG_SCOPE();

	GL_BindShader( NULL );
	GL_Blend( GL_TRUE );
	pglBlendFunc( GL_ONE, GL_ONE );
	GL_AlphaTest( GL_FALSE );
	GL_DepthMask( GL_FALSE );
	pglEnable( GL_DEPTH_TEST );
	pglDisable( GL_CULL_FACE );

	pglUseProgram( g_sparks.draw );
	SetCamera();
	pglUniform4fARB( 4, tr.fogEnabled ? tr.fogDensity : 0.0f, tr.fogStart, 0.0f, 0.0f );
	pglBindBufferBase( GL_SHADER_STORAGE_BUFFER, 0, g_sparks.buffer );
	pglBindVertexArray( g_sparks.vao );
	pglDrawArrays( GL_TRIANGLES, 0, g_sparks.used * 6 );
	pglBindVertexArray( 0 );
	pglUseProgram( 0 );

	pglEnable( GL_CULL_FACE );
	pglBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
	GL_Blend( GL_FALSE );
	GL_DepthMask( GL_TRUE );
}

void R_ClearGpuParticles( void )
{
	g_sparks.pending.clear();
	g_sparks.alive = 0.0;
	g_sparks.next = g_sparks.used = 0;

	if( g_sparks.buffer )
	{
		const std::vector<spark_t> empty( MAX_SPARKS, spark_t{} );
		pglBindBufferARB( GL_SHADER_STORAGE_BUFFER, g_sparks.buffer );
		pglBufferSubDataARB( GL_SHADER_STORAGE_BUFFER, 0, MAX_SPARKS * sizeof( spark_t ), empty.data( ));
		pglBindBufferARB( GL_SHADER_STORAGE_BUFFER, 0 );
	}
}

// r_gpu_sparks [count]: a burst in front of the view
void R_GpuSparksTest_f( void )
{
	const int count = gEngfuncs.Cmd_Argc() > 1 ? atoi( gEngfuncs.Cmd_Argv( 1 )) : 200;
	R_EmitGpuSparks( GetVieworg() + GetVForward() * 96.0f, Vector( 0.0f, 0.0f, 1.0f ), bound( 1, count, MAX_SPARKS ), 220.0f );
}

/*
gl_sprite_batch.cpp - sprite and particle quads of the translucent list, many in one draw call
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include <chrono>
#include <vector>
#include "hud.h"
#include "utils.h"
#include "gl_local.h"
#include "gl_sprite_batch.h"
#include "gl_cvars.h"
#include "gl_debug.h"
#include "world_scene.h"

namespace
{
	// textures in one draw call, two of the 16 units hold the depth and the picture of the scene
	constexpr int SLOTS = 14;

	// matches the buffer in sprite_batch_vp.glsl (std430)
	struct instance_t
	{
		float		corners[4][4];
		float		texcoords[4];	// u and v of the corner with 0 0, then of the one with 1 1
		float		params[4];	// shape, soft distance, age, random number
		uint32_t	color;
		uint32_t	data;	// slot of the texture, DATA_*
		uint32_t	unused[2];
	};

	std::vector<instance_t>	g_instances;
	TextureHandle		g_textures[SLOTS];
	int			g_numTextures;
	constexpr uint32_t DATA_ADDS = 256;
	constexpr uint32_t DATA_SPRITE = 512;

	bool			g_glow;		// drawn without depth test
	bool			g_twoSided;	// no faces are culled
	int			g_depthFrame = -1;
	GLuint			g_buffer, g_array;
	word			g_shader;
	int			g_sequence = -1;
	cvar_t			*r_sprite_batch;

	struct
	{
		int	count;
		float	size;
		bool	soft;
		int	frames;
		int	listed;
		double	cpu;
		std::chrono::steady_clock::time_point	start, lastReport;
	} g_bench;

	word Shader( void )
	{
		if( g_sequence != tr.glsl_valid_sequence )
		{
			g_sequence = tr.glsl_valid_sequence;
			g_shader = GL_FindShader( "forward/sprite_batch", "forward/sprite_batch", "forward/sprite_batch" );
		}
		return g_shader;
	}

	int Slot( TextureHandle texture )
	{
		for( int i = 0; i < g_numTextures; i++ )
		{
			if( g_textures[i].ToInt() == texture.ToInt( ))
				return i;
		}
		if( g_numTextures == SLOTS )
			return -1;
		g_textures[g_numTextures] = texture;
		return g_numTextures++;
	}

	void Bench_f( void )
	{
		g_bench.count = Q_max( 0, atoi( CMD_ARGV( 1 )));
		g_bench.size = CMD_ARGC() > 2 ? Q_atof( CMD_ARGV( 2 )) : 16.0f;
		g_bench.soft = CMD_ARGC() > 3 && !Q_stricmp( CMD_ARGV( 3 ), "soft" );
		g_bench.frames = 0;
		g_bench.cpu = 0.0;
		g_bench.lastReport = std::chrono::steady_clock::now();
	}
}

void SpriteBatch_Init( void )
{
	r_sprite_batch = CVAR_REGISTER( "r_sprite_batch", "1", FCVAR_ARCHIVE );
	ADD_COMMAND( "r_sprite_bench", Bench_f );
}

// appends to the batch, draws it first if the state differs
static void Append( instance_t &instance, TextureHandle texture, bool glow, bool twoSided )
{
	if( !g_instances.empty() && ( glow != g_glow || twoSided != g_twoSided ))
		SpriteBatch_Flush();

	int slot = Slot( texture );
	if( slot < 0 )
	{
		SpriteBatch_Flush();
		slot = Slot( texture );
	}
	g_glow = glow;
	g_twoSided = twoSided;

	instance.data |= slot;
	g_instances.push_back( instance );

	// one call each, to compare
	if( !r_sprite_batch->value )
		SpriteBatch_Flush();
}

static void AddSprite( const CTransEntry *entry )
{
	const bool glow = entry->m_iRenderMode == kRenderGlow;
	instance_t instance = {};

	for( int i = 0; i < 4; i++ )
	{
		const Vector &v = RI->frame.primverts[entry->m_iStartVertex + i];
		instance.corners[i][0] = v.x;
		instance.corners[i][1] = v.y;
		instance.corners[i][2] = v.z;
	}
	instance.texcoords[2] = instance.texcoords[3] = 1.0f;
	instance.color = entry->m_iColor;
	instance.data = DATA_SPRITE | (( glow || entry->m_iRenderMode == kRenderTransAdd ) ? DATA_ADDS : 0 );
	Append( instance, entry->m_hTexture, glow, false );
}

// soft, lit and procedural particles of the particle systems
static void AddParticle( const CTransEntry *entry )
{
	const particle_quad_t &quad = RI->frame.particles[entry->m_iStartVertex];
	instance_t instance = {};
	float soft = 0.0f;

	// the depth of the solid scene, needed once per frame. Mirrors and other views have none
	if( RP_NORMALPASS() && tr.screen_color.Initialized() && tr.screen_depth.Initialized( ))
	{
		if( g_depthFrame != tr.realframecount )
		{
			g_depthFrame = tr.realframecount;
			GL_CleanupDrawState();
			World_CaptureScreencopy( 0, 0, glState.width, glState.height, false, true );
		}
		soft = quad.soft;
	}

	// a shock wave shows what is already there, bent: it needs the picture up to here
	const bool wave = quad.shape == PARTICLE_SHOCKWAVE;
	if( wave )
	{
		if( !RP_NORMALPASS() || !tr.screen_color.Initialized( ))
			return;
		SpriteBatch_Flush();
		GL_CleanupDrawState();
		World_CaptureScreencopy( 0, 0, glState.width, glState.height, true, false );
	}

	// shells are seen from inside and outside, and they show a part of their texture
	const bool energy = quad.shape == PARTICLE_ENERGY;

	for( int i = 0; i < 4; i++ )
		VectorCopy( quad.verts[i], instance.corners[i] );

	// the first corner is the lower one of the left side, v1 of a shell is its top
	instance.texcoords[0] = energy ? quad.uv[0] : 0.0f;
	instance.texcoords[1] = energy ? quad.uv[3] : 0.0f;
	instance.texcoords[2] = energy ? quad.uv[2] : 1.0f;
	instance.texcoords[3] = energy ? quad.uv[1] : 1.0f;

	// a cloud is one square of its sheet
	if( quad.shape == PARTICLE_PUFF )
		memcpy( instance.texcoords, quad.uv, sizeof( instance.texcoords ));
	instance.params[0] = float( quad.shape );
	instance.params[1] = soft;
	instance.params[2] = quad.age;
	instance.params[3] = quad.seed;
	instance.color = entry->m_iColor;
	instance.data = ( entry->m_iRenderMode == kRenderTransAdd || entry->m_iRenderMode == kRenderGlow ) ? DATA_ADDS : 0;

	// the pieces of a bolt are turned to the view in either way round
	Append( instance, entry->m_hTexture, false, energy || quad.shape == PARTICLE_BOLT || quad.shape == PARTICLE_FOOTPRINT );

	if( wave )
		SpriteBatch_Flush();
}

bool SpriteBatch_Add( const CTransEntry *entry )
{
	const bool particle = entry->m_bDrawType == DRAWTYPE_PARTICLE;

	// solid sprites write depth and stay where they are
	if( !particle && ( entry->m_bDrawType != DRAWTYPE_QUAD || entry->m_iRenderMode == kRenderNormal ))
		return false;
	if( !Shader( ))
		return false;

	if( particle )
		AddParticle( entry );
	else AddSprite( entry );
	return true;
}

void SpriteBatch_Flush( void )
{
	if( g_instances.empty( ))
		return;

	GL_DEBUG_SCOPE();
	GL_CleanupDrawState();

	// premultiplied: blended and added light in one state, the order stays
	GL_Blend( GL_TRUE );
	pglBlendFunc( GL_ONE, GL_ONE_MINUS_SRC_ALPHA );
	GL_AlphaTest( GL_FALSE );
	GL_DepthMask( GL_FALSE );
	if( g_glow )
		pglDisable( GL_DEPTH_TEST );
	if( g_twoSided )
		GL_Cull( GL_NONE );

	GL_SyncViewMatrices();
	GL_BindShader( &glsl_programs[g_shader] );
	glsl_program_t *program = RI->currentshader;

	if( program == &glsl_programs[g_shader] )	// else it did not compile
	{
		for( int i = 0; i < program->numUniforms; i++ )
		{
			uniform_t *u = &program->uniforms[i];
			switch( u->type )
			{
			case UT_SCREENSIZEINV:
				u->SetValue( 1.0f / (float)glState.width, 1.0f / (float)glState.height );
				break;
			case UT_FOGPARAMS:
				u->SetValue( tr.fogColor[0], tr.fogColor[1], tr.fogColor[2], tr.fogDensity );
				break;
			case UT_FOGRANGE:
				u->SetValue( tr.fogStart, tr.fogHeight );
				break;
			default:
				ALERT( at_error, "%s: unhandled uniform %s\n", program->name, u->name );
				break;
			}
		}

		for( int i = 0; i < g_numTextures; i++ )
			GL_Bind( GL_TEXTURE0 + i, g_textures[i] );
		if( tr.screen_depth.Initialized( ))
			GL_Bind( GL_TEXTURE0 + SLOTS, tr.screen_depth );
		if( tr.screen_color.Initialized( ))
			GL_Bind( GL_TEXTURE0 + SLOTS + 1, tr.screen_color );

		GLint previous = 0;
		pglGetIntegerv( GL_VERTEX_ARRAY_BINDING, &previous );
		if( !g_array )
		{
			pglGenVertexArrays( 1, &g_array );
			pglGenBuffersARB( 1, &g_buffer );
		}
		pglBindVertexArray( g_array );
		pglBindBufferARB( GL_SHADER_STORAGE_BUFFER, g_buffer );
		pglBufferDataARB( GL_SHADER_STORAGE_BUFFER, g_instances.size() * sizeof( instance_t ), g_instances.data(), GL_STREAM_DRAW_ARB );
		pglBindBufferARB( GL_SHADER_STORAGE_BUFFER, 0 );
		pglBindBufferBase( GL_SHADER_STORAGE_BUFFER, 0, g_buffer );
		pglDrawArrays( GL_TRIANGLES, 0, GLsizei( g_instances.size() * 6 ));
		pglBindVertexArray( previous );

		r_stats.c_total_tris += int( g_instances.size( )) * 2;
		r_stats.num_flushes_total++;
	}

	GL_BindShader( NULL );
	GL_SelectTexture( GL_TEXTURE0 );
	if( g_twoSided )
		GL_Cull( GL_FRONT );
	if( g_glow )
		pglEnable( GL_DEPTH_TEST );
	g_instances.clear();
	g_numTextures = 0;
}

void SpriteBench_AddToDrawList( void )
{
	if( !g_bench.count || !RP_NORMALPASS( ))
		return;

	static const char *const names[] = { "sprites/glow01.spr", "sprites/steam1.spr", "sprites/flare1.spr", "sprites/zerogxplode.spr" };
	TextureHandle textures[4];

	for( int i = 0; i < 4; i++ )
	{
		const model_t *model = gEngfuncs.GetSpritePointer( LoadSprite( names[i] ));
		if( !model )
			return;
		textures[i] = R_GetSpriteTexture( model, 0 );
	}

	const Vector forward = GetVForward(), left = GetVLeft(), up = GetVUp();
	const float half = g_bench.size * 0.5f;

	// the same places every frame, spread through the view
	for( int i = 0; i < g_bench.count; i++ )
	{
		const uint32_t hash = uint32_t( i ) * 2654435761u;
		const float depth = 120.0f + float( i % 97 ) * 3.0f;
		const float x = float( hash % 1000u ) / 1000.0f - 0.5f;
		const float y = float(( hash / 1000u ) % 1000u ) / 1000.0f - 0.5f;
		const Vector origin = GetVieworg() + forward * depth + left * ( x * depth * 1.4f ) + up * ( y * depth * 0.8f );
		const Vector corners[4] =
		{
			origin - up * half - left * half,
			origin + up * half - left * half,
			origin + up * half + left * half,
			origin - up * half + left * half,
		};
		const int kind = i % 4;

		CTransEntry entry;

		// particles with a shader: smoke, flash and fire as an explosion has them
		if( g_bench.soft )
		{
			static const int shapes[4] = { PARTICLE_SMOKE, PARTICLE_FLASH, PARTICLE_FIRE, PARTICLE_SMOKE };
			particle_quad_t quad = {};
			for( int c = 0; c < 4; c++ )
			{
				quad.verts[c][0] = corners[c].x;
				quad.verts[c][1] = corners[c].y;
				quad.verts[c][2] = corners[c].z;
			}
			quad.shape = shapes[kind];
			quad.age = 0.3f;
			quad.seed = float( hash % 997u ) / 997.0f;
			quad.soft = 24.0f;
			entry.SetRenderParticle( quad, Vector4D( 0.8f, 0.6f, 0.4f, 0.4f ), tr.whiteTexture,
				quad.shape == PARTICLE_SMOKE ? kRenderTransTexture : kRenderTransAdd );
			entry.ComputeViewDistance( origin, origin );
			RI->frame.trans_list.AddToTail( entry );
			continue;
		}

		entry.SetRenderPrimitive( corners, Vector4D( 1.0f, 1.0f, 1.0f, 0.4f ), textures[kind],
			kind == 1 ? kRenderTransTexture : kRenderTransAdd );
		entry.ComputeViewDistance( origin, origin );
		RI->frame.trans_list.AddToTail( entry );
	}
}

void SpriteBench_BeginDraw( void )
{
	if( g_bench.count )
		g_bench.start = std::chrono::steady_clock::now();
}

void SpriteBench_EndDraw( void )
{
	if( !g_bench.count || !RP_NORMALPASS( ))
		return;

	const auto now = std::chrono::steady_clock::now();
	g_bench.cpu += std::chrono::duration<double, std::milli>( now - g_bench.start ).count();
	g_bench.frames++;
	g_bench.listed = RI->frame.trans_list.Count();

	const double span = std::chrono::duration<double, std::milli>( now - g_bench.lastReport ).count();
	if( span < 3000.0 )
		return;

	Msg( "sprite bench: %d sprites, size %g, batch %d, %d in the list: frame %.2f ms, translucent list on the CPU %.2f ms\n",
		g_bench.count, g_bench.size, (int)r_sprite_batch->value, g_bench.listed, span / g_bench.frames, g_bench.cpu / g_bench.frames );
	g_bench.frames = 0;
	g_bench.cpu = 0.0;
	g_bench.lastReport = now;
}

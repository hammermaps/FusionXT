/*
gl_sprite_batch.cpp - sprite quads of the translucent list, many in one draw call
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

namespace
{
	constexpr int SLOTS = 16;	// textures in one draw call, the minimum of OpenGL

	// matches the buffer in sprite_batch_vp.glsl (std430)
	struct instance_t
	{
		float		corners[4][4];
		uint32_t	color;
		uint32_t	data;	// slot of the texture, 256: adds light
		uint32_t	unused[2];
	};

	std::vector<instance_t>	g_instances;
	TextureHandle		g_textures[SLOTS];
	int			g_numTextures;
	bool			g_glow;		// drawn without depth test
	GLuint			g_buffer, g_array;
	word			g_shader;
	int			g_sequence = -1;
	cvar_t			*r_sprite_batch;

	struct
	{
		int	count;
		float	size;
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

bool SpriteBatch_Add( const CTransEntry *entry )
{
	// solid sprites write depth and stay where they are
	if( entry->m_bDrawType != DRAWTYPE_QUAD || entry->m_iRenderMode == kRenderNormal || !r_sprite_batch->value )
		return false;
	if( !Shader( ))
		return false;

	const bool glow = entry->m_iRenderMode == kRenderGlow;
	if( !g_instances.empty() && glow != g_glow )
		SpriteBatch_Flush();

	int slot = Slot( entry->m_hTexture );
	if( slot < 0 )
	{
		SpriteBatch_Flush();
		slot = Slot( entry->m_hTexture );
	}
	g_glow = glow;

	instance_t instance = {};
	for( int i = 0; i < 4; i++ )
	{
		const Vector &v = RI->frame.primverts[entry->m_iStartVertex + i];
		instance.corners[i][0] = v.x;
		instance.corners[i][1] = v.y;
		instance.corners[i][2] = v.z;
		instance.corners[i][3] = 1.0f;
	}
	instance.color = entry->m_iColor;
	instance.data = slot | (( glow || entry->m_iRenderMode == kRenderTransAdd ) ? 256 : 0 );
	g_instances.push_back( instance );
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
	GL_DepthMask( GL_FALSE );
	if( g_glow )
		pglDisable( GL_DEPTH_TEST );

	GL_SyncViewMatrices();
	GL_BindShader( &glsl_programs[g_shader] );

	if( RI->currentshader == &glsl_programs[g_shader] )
	{
		for( int i = 0; i < g_numTextures; i++ )
			GL_Bind( GL_TEXTURE0 + i, g_textures[i] );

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

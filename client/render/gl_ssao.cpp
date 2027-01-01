/*
gl_ssao.cpp - ambient occlusion in screen space
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "gl_local.h"
#include "utils.h"
#include "gl_ssao.h"
#include "gl_compute.h"
#include "gl_cvars.h"
#include "gl_shader.h"
#include "gl_gpu_timer.h"
#include "gl_debug.h"

namespace
{
	// the occlusion has half the size of the scene: r = occlusion, g = distance
	struct ssao_t
	{
		GLuint		occlusion, blur, apply, vao;
		TextureHandle	raw, smooth, sky;
		int		width, height;		// of the scene
		bool		loaded, hasSky;
	};

	ssao_t g_ssao;

	bool Wanted( void )
	{
		// only the player's view which covers the whole picture
		return CVAR_TO_BOOL( r_ssao ) && GL_Support( R_COMPUTE_SHADER ) && RP_NORMALPASS()
			&& RI->view.port[2] == glState.width && RI->view.port[3] == glState.height;
	}

	bool Prepare( void )
	{
		if( !g_ssao.loaded )
		{
			g_ssao.loaded = true;	// a broken shader is reported once
			g_ssao.occlusion = GL_LoadComputeProgram( "glsl/compute/ssao_cs.glsl" );
			g_ssao.blur = GL_LoadComputeProgram( "glsl/compute/ssao_blur_cs.glsl" );
			g_ssao.apply = GL_LoadPlainProgram( "glsl/compute/ssao_apply_vp.glsl", "glsl/compute/ssao_apply_fp.glsl" );
			pglGenVertexArrays( 1, &g_ssao.vao );
		}

		if( !g_ssao.occlusion || !g_ssao.blur || !g_ssao.apply )
			return false;

		if( g_ssao.width != glState.width || g_ssao.height != glState.height )
		{
			const int flags = TF_CLAMP | TF_NOMIPMAP | TF_ARB_FLOAT | TF_ARB_16BIT | TF_HAS_ALPHA;
			g_ssao.width = glState.width;
			g_ssao.height = glState.height;
			FREE_TEXTURE( g_ssao.raw );
			FREE_TEXTURE( g_ssao.smooth );
			FREE_TEXTURE( g_ssao.sky );
			g_ssao.raw = CREATE_TEXTURE( "*ssao_raw", ( g_ssao.width + 1 ) / 2, ( g_ssao.height + 1 ) / 2, NULL, flags );
			g_ssao.smooth = CREATE_TEXTURE( "*ssao_smooth", ( g_ssao.width + 1 ) / 2, ( g_ssao.height + 1 ) / 2, NULL, flags );
			g_ssao.sky = CREATE_TEXTURE( "*ssao_sky", g_ssao.width, g_ssao.height, NULL, TF_DEPTHBUFFER );
		}
		return true;
	}

	void Dispatch( GLuint program, TextureHandle target )
	{
		pglUseProgram( program );
		pglBindImageTexture( 0, target.GetGlHandle(), 0, GL_FALSE, 0, GL_WRITE_ONLY_ARB, GL_RGBA16F );
		pglDispatchCompute(( target.GetWidth() + 7 ) / 8, ( target.GetHeight() + 7 ) / 8, 1 );
		pglMemoryBarrier( GL_TEXTURE_FETCH_BARRIER_BIT );
	}
}

void R_CaptureSkyForOcclusion( void )
{
	if( !Wanted() || !Prepare( ))
		return;

	// not glCopyImageSubData: without gl_hdr it turned the whole picture upside down (NVIDIA)
	if( CVAR_TO_BOOL( gl_hdr ))
	{
		R_CopySceneDepth();	// resolves anti-aliasing
		pglBindFramebuffer( GL_READ_FRAMEBUFFER, tr.screencopy_fbo->id );
	}
	GL_Bind( GL_TEXTURE0, g_ssao.sky );
	pglCopyTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, 0, 0, g_ssao.width, g_ssao.height );
	if( CVAR_TO_BOOL( gl_hdr ))
		pglBindFramebuffer( GL_FRAMEBUFFER_EXT, glState.frameBuffer );
	GL_Bind( GL_TEXTURE0, TextureHandle::Null( ));
	g_ssao.hasSky = true;
}

void R_RenderAmbientOcclusion( void )
{
	if( !Wanted() || !Prepare( ))
		return;

	CGpuTimerScope gpuTimer( "ssao" );
	const bool hasSky = g_ssao.hasSky;
	g_ssao.hasSky = false;	// the next view has to capture its own
	GL_DEBUG_SCOPE();

	GL_BindShader( NULL );	// the cache of the renderer doesn't know the programs used here
	R_CopySceneDepth();

	const float tanX = tan( DEG2RAD( RI->view.fov_x * 0.5f ));
	const float tanY = tan( DEG2RAD( RI->view.fov_y * 0.5f ));

	GL_Bind( GL_TEXTURE1, hasSky ? g_ssao.sky : tr.screen_depth );
	GL_Bind( GL_TEXTURE0, tr.screen_depth );
	pglUseProgram( g_ssao.occlusion );
	pglUniform4fARB( 0, tanX, tanY, Z_NEAR, RI->view.farClip );
	pglUniform4fARB( 1, Q_max( r_ssao_radius->value, 1.0f ), bound( 0.0f, r_ssao_strength->value, 4.0f ), hasSky ? 1.0f : 0.0f, 0.0f );
	Dispatch( g_ssao.occlusion, g_ssao.raw );

	GL_Bind( GL_TEXTURE0, g_ssao.raw );
	Dispatch( g_ssao.blur, g_ssao.smooth );

	// multiply the scene by the occlusion
	GL_Bind( GL_TEXTURE1, g_ssao.smooth );
	GL_Bind( GL_TEXTURE0, tr.screen_depth );

	const bool show = r_ssao->value >= 2.0f;
	GL_Blend( show ? GL_FALSE : GL_TRUE );
	GL_AlphaTest( GL_FALSE );
	GL_DepthMask( GL_FALSE );
	pglBlendFunc( GL_ZERO, GL_SRC_COLOR );
	pglDisable( GL_DEPTH_TEST );
	pglDisable( GL_CULL_FACE );

	pglUseProgram( g_ssao.apply );
	pglUniform4fARB( 0, tanX, tanY, Z_NEAR, RI->view.farClip );
	pglUniform4fARB( 1, tr.fogEnabled ? tr.fogDensity : 0.0f, tr.fogStart, 0.0f, 0.0f );
	pglBindVertexArray( g_ssao.vao );
	pglDrawArrays( GL_TRIANGLES, 0, 3 );
	pglBindVertexArray( 0 );
	pglUseProgram( 0 );

	pglEnable( GL_CULL_FACE );
	pglEnable( GL_DEPTH_TEST );
	pglBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
	GL_Blend( GL_FALSE );
	GL_DepthMask( GL_TRUE );
	GL_Bind( GL_TEXTURE1, TextureHandle::Null( ));
	GL_Bind( GL_TEXTURE0, TextureHandle::Null( ));
}

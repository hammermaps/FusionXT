/*
gl_studio_shaders.cpp - shader permutations of studio models, split from gl_studio_draw.cpp
Copyright (C) 2019 Uncle Mike

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.       
*/

#include "profiler.h"
#include "gl_common.h"
#include "gl_local.h"
#include "world_scene.h"
#include "com_model.h"
#include "r_studioint.h"
#include "pm_movevars.h"
#include "gl_lightgroup.h"
#include "gl_studio.h"
#include "gl_sprite.h"
#include "event_api.h"
#include <mathlib.h>
#include "pm_defs.h"
#include "stringlib.h"
#include "triangleapi.h"
#include "entity_types.h"
#include "gl_shader.h"
#include "gl_world.h"
#include "gl_cvars.h"
#include "gl_weather_surface.h"
#include "render_api/debug_visualizer.h"
#include "render_api/renderer_callbacks.h"
#include "pose_borrow_setup.h"


word CStudioModelRenderer :: ShaderSceneForward( mstudiomaterial_t *mat, int lightmode, bool bone_weighting, int numbones, bool hdrVertexStream )
{
	char glname[64];
	char options[MAX_OPTIONS_LENGTH];
	bool shader_use_screencopy = false;
	bool using_screenrect = false;
	bool using_cubemaps = false;
	bool has_normalmap = false;
	// Material precompilation has no vertex-light instance. Only a real mesh
	// with an HDR stream can select this variant and inspect its cache.
	const bool hdrVertex = hdrVertexStream && lightmode == LIGHTSTATIC_VERTEX && CVAR_TO_BOOL(gl_hdr)
		&& FBitSet(RI->currententity->curstate.iuser1, CF_STATIC_ENTITY)
		&& m_pModelInstance->m_VlCache && m_pModelInstance->m_VlCache->hdrVertexLighting;
	const bool directionalLighting = FBitSet(world->features, WORLD_HAS_DELUXEMAP)
		|| hdrVertex
		|| (world->hdrProbes && CVAR_TO_BOOL(gl_hdr)
			&& !FBitSet(RI->currententity->curstate.iuser1, CF_STATIC_ENTITY));

	if( mat->forwardScene.IsValid() && mat->lastRenderMode == RI->currententity->curstate.rendermode
		&& (FBitSet(mat->forwardScene.GetShader()->status, SHADER_HDR_VERTEX_LIGHTING) != 0) == hdrVertex )
		return mat->forwardScene.GetHandle(); // valid

	bool flagAdditive = FBitSet(mat->flags, STUDIO_NF_ADDITIVE);
	bool flagMasked = FBitSet(mat->flags, STUDIO_NF_MASKED);
	bool texTransparent = flagAdditive || flagMasked;
	bool texAlphaToCoverage = FBitSet(mat->flags, STUDIO_NF_ALPHATOCOVERAGE);
	bool usingAlphaBlend = texTransparent && FBitSet(mat->flags, STUDIO_NF_HAS_ALPHA) && !texAlphaToCoverage;
	bool usingAberrations = mat->aberrationScale > 0.0f;
	bool usingRefractions = mat->refractScale > 0.0f;

	Q_strncpy( glname, "forward/scene_studio", sizeof( glname ));
	memset( options, 0, sizeof( options ));
	if (hdrVertex)
		GL_AddShaderDirective(options, "HDR_VERTEX_LIGHTING");

	if( numbones == 1 )
		GL_AddShaderDirective( options, "MAXSTUDIOBONES 1" );

	if( bone_weighting )
		GL_AddShaderDirective( options, "APPLY_BONE_WEIGHTING" );

	if( FBitSet( mat->flags, STUDIO_NF_CHROME ))
		GL_AddShaderDirective( options, "HAS_CHROME" );

	if( RI->currententity->curstate.rendermode == kRenderTransAdd || RI->currententity->curstate.rendermode == kRenderGlow )
	{
		// additive and glow is always fullbright
		GL_AddShaderDirective( options, "LIGHTING_FULLBRIGHT" );

		//if( RI->currententity->curstate.rendermode == kRenderTransAdd )
		//	shader_use_screencopy = true;
	}
	else if( FBitSet( mat->flags, STUDIO_NF_FULLBRIGHT ) || R_FullBright() || FBitSet( RI->currententity->curstate.effects, EF_FULLBRIGHT ))
	{
		GL_AddShaderDirective( options, "LIGHTING_FULLBRIGHT" );
	}
	else
	{
		if (CVAR_TO_BOOL(cv_brdf))
		{
			GL_AddShaderDirective(options, "APPLY_PBS");
			using_cubemaps = true;
		}

		GL_AddVanillaLight( options );

		if( lightmode == LIGHTSTATIC_VERTEX )
			GL_AddShaderDirective( options, "VERTEX_LIGHTING" );
		else if( lightmode == LIGHTSTATIC_SURFACE )
			GL_AddShaderDirective( options, "SURFACE_LIGHTING" );
		else if( FBitSet( mat->flags, STUDIO_NF_FLATSHADE ))
			GL_AddShaderDirective( options, "LIGHTING_FLATSHADE" );

		if( lightmode == LIGHTSTATIC_SURFACE )
		{
			// process lightstyles
			for( int i = 0; i < MAXLIGHTMAPS && m_pModelInstance->styles[i] != LS_NONE; i++ )
			{
				if (!R_UseSkyLightstyle(m_pModelInstance->styles[i]))
					continue;	// skip the sunlight due realtime sun is enabled

				GL_AddShaderDirective( options, va( "APPLY_STYLE%i", i ));
			}

			if( FBitSet( world->features, WORLD_HAS_DELUXEMAP ))
				GL_AddShaderDirective( options, "HAS_DELUXEMAP" );
		}

		// debug visualization
		if( r_lightmap->value > 0.0f && r_lightmap->value <= 2.0f )
		{
			if( r_lightmap->value == 1.0f && worldmodel->lightdata )
				GL_AddShaderDirective( options, "LIGHTMAP_DEBUG" );
			else if( r_lightmap->value == 2.0f && FBitSet( world->features, WORLD_HAS_DELUXEMAP ))
				GL_AddShaderDirective( options, "LIGHTVEC_DEBUG" );
		}

		// HDR SH supplies directional lighting even without a deluxe-map lump.
		if( !RP_CUBEPASS() && ( CVAR_TO_BOOL( cv_bump ) && directionalLighting && FBitSet( mat->flags, STUDIO_NF_NORMALMAP )))
		{
			has_normalmap = true;
			GL_AddShaderDirective( options, "HAS_NORMALMAP" );
			GL_EncodeNormal( options, mat->gl_normalmap_id );
			GL_AddShaderDirective( options, "COMPUTE_TBN" );
		}

		// parallax mapping
		if (FBitSet(mat->flags, STUDIO_NF_HEIGHTMAP) && mat->reliefScale > 0.0f)
		{
			if (cv_parallax->value > 0.0f)
			{
				if (cv_parallax->value == 1.0f)
					GL_AddShaderDirective(options, "PARALLAX_SIMPLE");
				else if (cv_parallax->value >= 2.0f)
					GL_AddShaderDirective(options, "PARALLAX_OCCLUSION");
			}
		}

		// deluxemap required
		if( !RP_CUBEPASS() && ( CVAR_TO_BOOL( cv_specular ) && directionalLighting && FBitSet( mat->flags, STUDIO_NF_GLOSSMAP )))
			GL_AddShaderDirective( options, "HAS_GLOSSMAP" );

		if( FBitSet( mat->flags, STUDIO_NF_LUMA ))
			GL_AddShaderDirective( options, "HAS_LUMA" );
	}

	if (has_normalmap)
	{
		if (usingAberrations) {
			GL_AddShaderDirective(options, "APPLY_ABERRATION");
		}
		if (usingRefractions) {
			GL_AddShaderDirective(options, "APPLY_REFRACTION");
		}
	}

	if(( world->num_cubemaps > 0 ) && CVAR_TO_BOOL( r_cubemap ) && (mat->reflectScale > 0.0f) && !RP_CUBEPASS( ))
	{
		GL_AddShaderDirective( options, "REFLECTION_CUBEMAP" );
		using_cubemaps = true;
	}

	if (R_HasWeatherSurfaces())
		GL_AddShaderDirective( options, "APPLY_WEATHER" );

	if (flagMasked)
		GL_AddShaderDirective( options, "ALPHA_TEST_STATE" );

	if (tr.fogEnabled && !RP_CUBEPASS())
		GL_AddShaderDirective( options, "APPLY_FOG_EXP" );

	// mixed mode: solid & transparent controlled by alpha-channel
	if (texTransparent && RI->currententity->curstate.rendermode != kRenderGlow)
	{
		if (usingAlphaBlend) {
			GL_AddShaderDirective(options, "ALPHA_BLENDING");
		}
		else if (texAlphaToCoverage && GL_UsingAlphaToCoverage()) 
		{
			if (GL_Support(R_A2C_DITHER_CONTROL)) 
			{
				// enable macro only when we're disabled dithering for A2C
				GL_AddShaderDirective(options, "ALPHA_TO_COVERAGE");
			}
		}
	}

	//if( RI->currententity->curstate.rendermode == kRenderTransColor || RI->currententity->curstate.rendermode == kRenderTransTexture )
	//	shader_use_screencopy = true;

	if (has_normalmap && texTransparent && (usingAberrations || usingRefractions)) {
		shader_use_screencopy = true;
	}

	if( shader_use_screencopy )
		GL_AddShaderDirective( options, "USING_SCREENCOPY" );

	if( FBitSet( mat->flags, STUDIO_NF_HAS_DETAIL ) && CVAR_TO_BOOL( r_detailtextures ))
		GL_AddShaderDirective( options, "HAS_DETAIL" );

	word shaderNum = GL_FindUberShader( glname, options );
	if( !shaderNum )
	{
		SetBits( mat->flags, STUDIO_NF_NODRAW );
		return 0; // something bad happens
	}

	if( shader_use_screencopy )
		GL_AddShaderFeature( shaderNum, SHADER_USE_SCREENCOPY );

	if( using_cubemaps )
		GL_AddShaderFeature( shaderNum, SHADER_USE_CUBEMAPS );
	if (hdrVertex)
		GL_AddShaderFeature(shaderNum, SHADER_HDR_VERTEX_LIGHTING);

	// done
	mat->lastRenderMode = RI->currententity->curstate.rendermode;
	ClearBits( mat->flags, STUDIO_NF_NODRAW );
	mat->forwardScene.SetShader( shaderNum );

	return shaderNum;
}

word CStudioModelRenderer :: ShaderLightForward( CDynLight *dl, mstudiomaterial_t *mat, bool bone_weighting, int numbones )
{
	char glname[64];
	char options[MAX_OPTIONS_LENGTH];
	int32_t lightShadowType = !FBitSet(dl->flags, DLF_NOSHADOWS) ? 0 : 1;

	switch( dl->type )
	{
		case LIGHT_SPOT:
			if (mat->forwardLightSpot[lightShadowType].IsValid()) {
				return mat->forwardLightSpot[lightShadowType].GetHandle(); // valid
			}
			break;
		case LIGHT_OMNI:
			if (mat->forwardLightOmni[lightShadowType].IsValid()) {
				return mat->forwardLightOmni[lightShadowType].GetHandle(); // valid
			}
			break;
		case LIGHT_DIRECTIONAL:
			if (mat->forwardLightProj.IsValid()) {
				return mat->forwardLightProj.GetHandle(); // valid
			}
			break;
	}

	Q_strncpy( glname, "forward/light_studio", sizeof( glname ));
	memset( options, 0, sizeof( options ));

	switch( dl->type )
	{
	case LIGHT_SPOT:
		GL_AddShaderDirective( options, "LIGHT_SPOT" );
		break;
	case LIGHT_OMNI:
		GL_AddShaderDirective( options, "LIGHT_OMNI" );
		break;
	case LIGHT_DIRECTIONAL:
		GL_AddShaderDirective( options, "LIGHT_PROJ" );
		break;
	}

	if( numbones == 1 )
		GL_AddShaderDirective( options, "MAXSTUDIOBONES 1" );

	if( bone_weighting )
		GL_AddShaderDirective( options, "APPLY_BONE_WEIGHTING" );

	if( FBitSet( mat->flags, STUDIO_NF_CHROME ))
		GL_AddShaderDirective( options, "HAS_CHROME" );

	if( CVAR_TO_BOOL( cv_brdf ))
		GL_AddShaderDirective( options, "APPLY_PBS" );

	GL_AddVanillaLight( options );

	if( FBitSet( mat->flags, STUDIO_NF_HAS_DETAIL ) && CVAR_TO_BOOL( r_detailtextures ))
		GL_AddShaderDirective( options, "HAS_DETAIL" );

	if( CVAR_TO_BOOL( cv_bump ) && FBitSet( mat->flags, STUDIO_NF_NORMALMAP ) && !FBitSet( dl->flags, DLF_NOBUMP ))
	{
		GL_AddShaderDirective( options, "HAS_NORMALMAP" );
		GL_EncodeNormal( options, mat->gl_normalmap_id );
		GL_AddShaderDirective( options, "COMPUTE_TBN" );
	}

	// parallax mapping
	if (FBitSet(mat->flags, STUDIO_NF_HEIGHTMAP) && mat->reliefScale > 0.0f)
	{
		if (cv_parallax->value > 0.0f)
		{
			if (cv_parallax->value == 1.0f)
				GL_AddShaderDirective(options, "PARALLAX_SIMPLE");
			else if (cv_parallax->value >= 2.0f)
				GL_AddShaderDirective(options, "PARALLAX_OCCLUSION");
		}
	}

	// debug visualization
	if( r_lightmap->value > 0.0f && r_lightmap->value <= 2.0f )
	{
		if( r_lightmap->value == 1.0f && worldmodel->lightdata )
			GL_AddShaderDirective( options, "LIGHTMAP_DEBUG" );
		else if( r_lightmap->value == 2.0f && FBitSet( world->features, WORLD_HAS_DELUXEMAP ))
			GL_AddShaderDirective( options, "LIGHTVEC_DEBUG" );
	}

	if( CVAR_TO_BOOL( cv_specular ) && FBitSet( mat->flags, STUDIO_NF_GLOSSMAP ))
		GL_AddShaderDirective( options, "HAS_GLOSSMAP" );

	if( CVAR_TO_BOOL( r_shadows ) && !FBitSet( dl->flags, DLF_NOSHADOWS ))
	{
		int shadow_smooth_type = static_cast<int>(r_shadows->value);
		if( dl->type == LIGHT_DIRECTIONAL && CVAR_TO_BOOL( r_sunshadows ))
		{
			GL_AddShaderDirective( options, "APPLY_SHADOW" );
			if (shadow_smooth_type == 4)
				GL_AddShaderDirective(options, "SHADOW_VOGEL_DISK");
		}
		else
		{
			GL_AddShaderDirective( options, "APPLY_SHADOW" );
			if (shadow_smooth_type == 2)
				GL_AddShaderDirective(options, "SHADOW_PCF2X2");
			else if (shadow_smooth_type == 3)
				GL_AddShaderDirective(options, "SHADOW_PCF3X3");
			else if (shadow_smooth_type == 4)
				GL_AddShaderDirective(options, "SHADOW_VOGEL_DISK");
		}
	}

	if( R_HasWeatherSurfaces( ))
		GL_AddShaderDirective( options, "APPLY_WEATHER" );

	if( tr.fogEnabled && !RP_CUBEPASS( ))
		GL_AddShaderDirective( options, "APPLY_FOG_EXP" );

	word shaderNum = GL_FindUberShader( glname, options );

	if( !shaderNum )
	{
		if( dl->type == LIGHT_DIRECTIONAL )
			SetBits( mat->flags, STUDIO_NF_NOSUNLIGHT );
		else SetBits( mat->flags, STUDIO_NF_NODLIGHT );

		return 0; // something bad happens
	}

	// done
	switch( dl->type )
	{
	case LIGHT_SPOT:
		mat->forwardLightSpot[lightShadowType].SetShader(shaderNum);
		ClearBits( mat->flags, STUDIO_NF_NODLIGHT );
		break;
	case LIGHT_OMNI:
		mat->forwardLightOmni[lightShadowType].SetShader( shaderNum );
		ClearBits( mat->flags, STUDIO_NF_NODLIGHT );
		break;
	case LIGHT_DIRECTIONAL:
		mat->forwardLightProj.SetShader( shaderNum );
		ClearBits( mat->flags, STUDIO_NF_NOSUNLIGHT );
		break;
	}

	return shaderNum;
}

word CStudioModelRenderer :: ShaderSceneDepth( mstudiomaterial_t *mat, bool bone_weighting, int numbones )
{
	char glname[64];
	char options[MAX_OPTIONS_LENGTH];

	if( mat->forwardDepth.IsValid( ))
		return mat->forwardDepth.GetHandle(); // valid

	Q_strncpy( glname, "forward/depth_studio", sizeof( glname ));
	memset( options, 0, sizeof( options ));

	if( numbones == 1 )
		GL_AddShaderDirective( options, "MAXSTUDIOBONES 1" );

	if( bone_weighting )
		GL_AddShaderDirective( options, "APPLY_BONE_WEIGHTING" );

	if( FBitSet( mat->flags, STUDIO_NF_MASKED|STUDIO_NF_HAS_ALPHA ))
		GL_AddShaderDirective( options, "ALPHA_TEST_STATE" );

	word shaderNum = GL_FindUberShader( glname, options );
	if( !shaderNum ) return 0; // something bad happens

	mat->forwardDepth.SetShader( shaderNum );

	return shaderNum;
}

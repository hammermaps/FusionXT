/*
scene_foliage_vp.glsl - trees and bushes with the light of the map
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "view_matrices.h"
#include "const.h"
#include "mathlib.h"
#include "foliage.h"

in vec3	attr_Tangent;	// per instance: ambient light from above
in vec3	attr_Binormal;	// per instance: ambient light from below
in vec3	attr_LightColor;	// per instance: direct light
in vec3	attr_LightVecs;	// per instance: direction to it

out vec2	var_TexDiffuse;
out vec3	var_Normal;
out vec3	var_Instance;
out vec3	var_AmbientUp;
out vec3	var_AmbientDown;
out vec3	var_DiffuseLight;
out vec3	var_LightDir;

void main( void )
{
	vec4 worldpos = vec4( FoliagePosition( var_TexDiffuse ), 1.0 );
	gl_Position = view_ModelViewProjection * worldpos;
	gl_ClipVertex = view_ModelView * worldpos;
#if defined( APPLY_WEATHER )
	var_Weather = WeatherPlant( worldpos.xyz, u_ViewOrigin );
#endif

	var_Normal = FoliageRotate( attr_Normal );
	var_Instance = attr_LightNums1.xyz;
	var_AmbientUp = attr_Tangent;
	var_AmbientDown = attr_Binormal;
	var_DiffuseLight = attr_LightColor;
	var_LightDir = attr_LightVecs;
}

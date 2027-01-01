/*
light_foliage_vp.glsl - dynamic light on trees and bushes
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "view_matrices.h"
#include "const.h"
#include "mathlib.h"
#include "matrix.h"
#include "foliage.h"

uniform mat4	u_LightViewProjMatrix;
uniform vec4	u_LightOrigin;

out vec2	var_TexDiffuse;
out vec3	var_Normal;
out vec3	var_Instance;
out vec3	var_LightVec;

#if defined( LIGHT_SPOT )
out vec4	var_ProjCoord;
#endif

#if defined( LIGHT_SPOT ) || defined( LIGHT_PROJ )
out vec4	var_ShadowCoord;
#endif

void main( void )
{
	vec4 worldpos = vec4( FoliagePosition( var_TexDiffuse ), 1.0 );
	gl_Position = view_ModelViewProjection * worldpos;
	gl_ClipVertex = view_ModelView * worldpos;
#if defined( APPLY_WEATHER )
	var_Weather = WeatherPlant( worldpos.xyz, u_ViewOrigin );
#endif

#if defined( LIGHT_SPOT )
	var_ProjCoord = ( Mat4Texture( -0.5 ) * u_LightViewProjMatrix ) * worldpos;
#if defined( APPLY_SHADOW )
	var_ShadowCoord = ( Mat4Texture( 0.5 ) * u_LightViewProjMatrix ) * worldpos;
#endif
#elif defined( LIGHT_PROJ )
	var_ShadowCoord = worldpos;
#endif
	var_Normal = FoliageRotate( attr_Normal );
	var_Instance = attr_LightNums1.xyz;
	var_LightVec = u_LightOrigin.xyz - worldpos.xyz;
}

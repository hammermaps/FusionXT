/*
decal_shade_fp.glsl - decals with an alpha channel in the light of dynamic lights
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/
#include "texfetch.h"

uniform sampler2D	u_DecalMap;

varying vec2	var_TexCoord;
varying float	var_Strength;

// The light passes add the colour of the bare surface on top of the decal. This
// multiplies the sum with the colour of the decal: a hole stays dark, blood red.
void main( void )
{
	vec4 albedo = decalmap2D( u_DecalMap, var_TexCoord );
	vec3 factor = mix( vec3( 1.0 ), min( albedo.rgb * 2.0, vec3( 1.0 )), albedo.a * var_Strength );

	gl_FragColor = vec4( factor, 1.0 );
}

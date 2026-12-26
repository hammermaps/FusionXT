/*
decal_shade_vp.glsl - decals with an alpha channel in the light of dynamic lights
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/
attribute vec3	attr_Position;
attribute vec4	attr_TexCoord0;	// decal, surface
attribute vec4	attr_TexCoord1;	// x: strength

uniform mat4	u_ModelMatrix;

varying vec2	var_TexCoord;
varying float	var_Strength;

void main( void )
{
	vec4 worldpos = u_ModelMatrix * vec4( attr_Position, 1.0 );

	gl_Position = gl_ModelViewProjectionMatrix * worldpos;
	gl_ClipVertex = gl_ModelViewMatrix * worldpos;
	var_TexCoord = attr_TexCoord0.xy;
	var_Strength = attr_TexCoord1.x;
}

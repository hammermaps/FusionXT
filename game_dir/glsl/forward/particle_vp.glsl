/*
particle_vp.glsl - soft, lit and procedural particles
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "view_matrices.h"
in vec3		attr_Position;
in vec4		attr_TexCoord0;
in vec4		attr_TexCoord1;
in vec4		attr_LightColor;

out vec4	var_TexCoord;	// place in the quad, age 0 - 1, random number
out vec2	var_Params;	// shape + 4 if additive, soft distance
out vec4	var_Color;

void main( void )
{
	var_TexCoord = attr_TexCoord0;
	var_Params = attr_TexCoord1.xy;
	var_Color = attr_LightColor;
	gl_Position = view_ModelViewProjection * vec4( attr_Position, 1.0 );
}

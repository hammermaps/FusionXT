/*
particle_vp.glsl - soft, lit and procedural particles
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "view_matrices.h"
out vec4	var_TexCoord;	// place in the quad, age 0 - 1, random number
out vec2	var_Params;	// shape + 4 if additive, soft distance
out vec4	var_Color;

void main( void )
{
	var_TexCoord = gl_MultiTexCoord0;
	var_Params = gl_MultiTexCoord1.xy;
	var_Color = gl_Color;
	gl_Position = view_ModelViewProjection * gl_Vertex;
}

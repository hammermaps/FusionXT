/*
immediate_vp.glsl - corners of gl_immediate without a shader of their own: texture times color
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "view_matrices.h"

in vec3		attr_Position;
in vec4		attr_TexCoord0;
in vec4		attr_LightColor;

out vec2	var_TexCoord;
out vec4	var_Color;

// the sky depth passes (sky_depth_vp.glsl) have to agree to the last bit
invariant gl_Position;

void main( void )
{
	var_TexCoord = attr_TexCoord0.xy;
	var_Color = attr_LightColor;
	gl_Position = view_ModelViewProjection * vec4( attr_Position, 1.0 );
}

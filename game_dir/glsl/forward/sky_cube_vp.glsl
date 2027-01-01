/*
sky_cube_vp.glsl - converts the sides of a sky into a cubemap
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

in vec3		attr_Position;
in vec4		attr_TexCoord0;

out vec3	var_TexCoord;

void main( void )
{
	gl_Position = vec4( attr_Position, 1.0 );
	var_TexCoord = attr_TexCoord0.xyz;
}

/*
immediate_fp.glsl - corners of gl_immediate without a shader of their own: texture times color
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

uniform sampler2D	u_ColorMap;

in vec2		var_TexCoord;
in vec4		var_Color;

void main( void )
{
	out_FragColor = texture( u_ColorMap, var_TexCoord ) * var_Color;
}

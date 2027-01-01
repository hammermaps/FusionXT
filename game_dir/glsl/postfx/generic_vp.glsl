/*
generic_vp.glsl - generic vertex program
Copyright (C) 2014 Uncle Mike

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/

#include "view_matrices.h"
in vec3		attr_Position;
in vec4		attr_TexCoord0;
in vec3		attr_Normal;

out vec4	var_Vertex;
out vec3 	var_Normal;
out vec2	var_TexCoord;

#if defined( NIGHT_VISION )
uniform sampler2D	u_ScreenMap;
out float		var_NightGain;

// Bright surroundings turn the amplifier of the night vision down. The same for
// the whole picture, so the corners of the quad are enough.
float NightGain( void )
{
	float sum = 0.0;
	for( int x = 0; x < 3; x++ )
	{
		for( int y = 0; y < 3; y++ )
		{
			vec2 point = vec2( 0.3, 0.3 ) + vec2( x, y ) * 0.2;
			float light = dot( textureLod( u_ScreenMap, point, 0.0 ).rgb, vec3( 0.2126, 0.7152, 0.0722 ));
			sum += light * (( x == 1 && y == 1 ) ? 4.0 : 1.0 );
		}
	}
	return max( 7.0 / ( 1.0 + 9.0 * max( sum / 12.0 - 0.06, 0.0 )), 2.5 );
}
#endif

void main( void )
{
#if defined( NIGHT_VISION )
	var_NightGain = NightGain();
#endif
	var_Vertex = vec4( attr_Position, 1.0 );

	var_Normal = attr_Normal;

	var_TexCoord = attr_TexCoord0.xy;

	gl_Position = view_ModelViewProjection * vec4( attr_Position, 1.0 );
}
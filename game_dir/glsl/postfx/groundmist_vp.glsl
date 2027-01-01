/*
groundmist_vp.glsl - mist above wet ground
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "view_matrices.h"
#include "mathlib.h"

in vec3		attr_Position;
in vec4		attr_TexCoord0;
in vec3		attr_Normal;

out vec2	var_TexCoord;
out vec3	var_Ray;		// the depth of the view is 1
out vec3	var_MistColor;

#if defined( WEATHER_SKY )
uniform samplerCube	u_WeatherSky;
#endif

void main( void )
{
	var_TexCoord = attr_TexCoord0.xy;
	var_Ray = attr_Normal;
	gl_Position = view_ModelViewProjection * vec4( attr_Position, 1.0 );

	var_MistColor = vec3( 0.25 );
#if defined( WEATHER_SKY )
	// mist has the brightness of the sky, but not much of its color
	vec3 sky = vec3( 0.0 );
	for( int i = 0; i < 24; i++ )
	{
		float angle = float( i ) * 2.399963;
		sky += ConvertSRGBToLinear( textureLod( u_WeatherSky, vec3( cos( angle ), sin( angle ), 0.1 + float( i ) * 0.05 ), 0.0 ).rgb );
	}
	sky /= 24.0;
	var_MistColor = mix( vec3( GetLuminance( sky )), sky, 0.25 );
#endif
}

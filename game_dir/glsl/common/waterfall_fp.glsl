/*
waterfall_fp.glsl - water that falls from an edge, with spray and mist below
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "mathlib.h"

#define PERIOD	64.0

in vec2	var_TexCoord;
in vec4	var_Color;
in vec3	var_Flow;

uniform vec4	u_WaterfallParams[4];

float Hash( vec2 cell )
{
	return fract( sin( dot( cell, vec2( 127.1, 311.7 ))) * 43758.5453 );
}

// value noise which repeats along y
float Noise( vec2 point, float period )
{
	vec2 cell = floor( point ), part = fract( point );
	part = part * part * ( 3.0 - 2.0 * part );
	float y0 = mod( cell.y, period ), y1 = mod( cell.y + 1.0, period );
	return mix( mix( Hash( vec2( cell.x, y0 )), Hash( vec2( cell.x + 1.0, y0 )), part.x ),
		mix( Hash( vec2( cell.x, y1 )), Hash( vec2( cell.x + 1.0, y1 )), part.x ), part.y );
}

void main( void )
{
	float alpha;
	vec3 color = var_Color.rgb;

#if !defined( WATERFALL_PARTICLES )
	float density = u_WaterfallParams[2].y;
	// a piece of water keeps its pattern while it falls, so it moves as fast as the water
	float source = var_Flow.y - var_Flow.x;
	float wide = Noise( vec2( var_TexCoord.x / 24.0, source * 4.0 ), PERIOD * 4.0 );
	float streak = Noise( vec2( var_TexCoord.x / 5.0 + wide * 1.5, source * 11.0 ), PERIOD * 11.0 );
	float foam = Noise( vec2( var_TexCoord.x / 2.5, source * 29.0 ), PERIOD * 29.0 );

	float down = var_Flow.z;
	// clear and dark at the edge, broken and white further down
	float white = saturate( streak * 0.7 + foam * 0.5 - 0.45 + down * 0.45 );
	color *= mix( vec3( 0.32, 0.45, 0.52 ), vec3( 1.0 ), white );
	alpha = 0.28 + 0.45 * wide * streak + 0.55 * white;
	// torn apart below
	alpha *= 1.0 - saturate(( down - 0.4 ) * ( 0.9 - streak ) * 1.6 );
	// ragged at the sides, soft at the edge
	float edge = 0.5 - abs( var_TexCoord.y - 0.5 );
	alpha *= smoothstep( 0.0, 0.05 + 0.08 * wide, edge ) * smoothstep( 0.0, 0.03, down );
	alpha *= density * var_Color.a;
#else
	float radius = length( var_TexCoord );
	if( var_Flow.z < 1.5 )
		alpha = var_Color.a * ( 1.0 - smoothstep( 0.5, 1.0, radius ));
	else
	{
		float ragged = Hash( floor( var_TexCoord * 3.0 + var_Flow.xy ));
		alpha = var_Color.a * ( 1.0 - smoothstep( 0.0, 1.0, radius )) * ( 0.85 + 0.15 * ragged );
	}
#endif

	if( alpha <= 0.003 )
		discard;
	out_FragColor = vec4( color, min( alpha, 0.96 ));
}

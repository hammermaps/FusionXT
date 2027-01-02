/*
waterfall_vp.glsl - water that falls from an edge, with spray and mist below
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "view_matrices.h"
#include "mathlib.h"
#include "fog.h"

#define PERIOD	64.0	// same value in gl_waterfall.cpp
#define GRAVITY	800.0

in vec4	attr_Position;	// across, down, kind
in vec4	attr_Normal;	// random numbers

// origin and time; direction, width and drop; speed, density, mist; color
uniform vec4	u_WaterfallParams[4];
uniform vec3	u_ViewOrigin;
uniform vec4	u_FogParams;

out vec2	var_TexCoord;
out vec4	var_Color;
out vec3	var_Flow;	// time since the water left the edge, now, kind

// a movement which repeats a whole number of times in the period
float Cycle( float time, float duration )
{
	return time * max( floor( PERIOD / duration + 0.5 ), 1.0 ) / PERIOD;
}

void main( void )
{
	vec3 origin = u_WaterfallParams[0].xyz;
	float time = u_WaterfallParams[0].w;
	vec3 forward = vec3( u_WaterfallParams[1].xy, 0.0 );
	vec3 side = vec3( forward.y, -forward.x, 0.0 );
	float width = u_WaterfallParams[1].z;
	float drop = u_WaterfallParams[1].w;
	float speed = u_WaterfallParams[2].x;
	float fallTime = sqrt( 2.0 * drop / GRAVITY );
	vec3 landing = origin + forward * ( speed * fallTime ) - vec3( 0.0, 0.0, drop );
	vec3 position;
	float alpha = 1.0;

#if !defined( WATERFALL_PARTICLES )
	float across = attr_Position.x - 0.5;
	// more rows where the water is slow and bends over the edge
	float t = fallTime * attr_Position.y;
	float spread = 1.0 + 0.25 * attr_Position.y;
	float wave = sin( across * width * 0.11 + ( t - time ) * 6.2831853 * 3.0 ) * 3.0 * attr_Position.y;
	position = origin + side * ( across * width * spread ) + forward * ( speed * t + wave ) - vec3( 0.0, 0.0, 0.5 * GRAVITY * t * t );
	var_TexCoord = vec2( across * width, attr_Position.x );
	var_Flow = vec3( t, time, attr_Position.y );
#else
	vec4 random = attr_Normal;
	vec2 corner = attr_Position.xy;
	vec3 view = normalize( u_ViewOrigin - landing );
	vec3 right = normalize( cross( vec3( 0.0, 0.0, 1.0 ), view ) + vec3( 0.0001, 0.0, 0.0 ));
	vec3 up = cross( view, right );
	vec3 base = landing + side * (( random.x - 0.5 ) * width * 1.25 );
	float size;

	if( attr_Position.z < 1.5 )
	{
		// drops thrown up by the impact
		float phase = Cycle( time, 0.4 + 0.5 * random.y ) + random.w;
		float age = fract( phase );
		float life = 0.4 + 0.5 * random.y;
		float t = age * life;
		float rise = ( 60.0 + 180.0 * random.z ) * min( sqrt( drop / 128.0 ), 1.5 );
		base += forward * (( random.w - 0.35 ) * 110.0 * t ) + side * (( random.z - 0.5 ) * 60.0 * t );
		base.z += rise * t - 0.5 * 500.0 * t * t;
		size = 0.6 + 1.1 * random.y;
		alpha = 0.8 * ( 1.0 - age ) * step( landing.z - 2.0, base.z );
		var_Flow = vec3( 0.0, 0.0, 1.0 );
	}
	else
	{
		// mist which swells and drifts up
		float age = fract( Cycle( time, 2.0 + 2.0 * random.y ) + random.w );
		float big = clamp( sqrt( drop / 128.0 ), 0.5, 2.0 ) * u_WaterfallParams[2].z;
		base += forward * (( random.z - 0.3 ) * 40.0 + age * 40.0 * random.z ) + vec3( 0.0, 0.0, age * 50.0 * big * random.y + 4.0 );
		size = ( 10.0 + 34.0 * age ) * big;
		alpha = 0.1 * sin( age * 3.14159265 );
		var_Flow = vec3( random.x * 20.0, random.z * 20.0, 2.0 );
	}
	position = base + ( right * corner.x + up * corner.y ) * size;
	// soft where the mist reaches into the ground or the water
	if( attr_Position.z > 1.5 )
		alpha *= saturate(( position.z - landing.z ) / ( size * 0.8 ) + 0.4 );
	// what is right before the eyes does not cover everything
	alpha *= saturate(( length( position - u_ViewOrigin ) - 16.0 ) / 64.0 );
	var_TexCoord = corner;
#endif

	vec3 color = u_WaterfallParams[3].rgb;
	var_Color = vec4( CalculateFog( color, u_FogParams, length( position - u_ViewOrigin )), alpha );
	gl_Position = view_ModelViewProjection * vec4( position, 1.0 );
}

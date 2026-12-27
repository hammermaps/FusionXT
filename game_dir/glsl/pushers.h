/*
pushers.h - plants give way to players and monsters
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#ifndef PUSHERS_H
#define PUSHERS_H

// must match MAX_PUSHERS in gl_pushers.h
#define MAX_PUSHERS	8

uniform vec4	u_Pushers[MAX_PUSHERS];	// position of the feet, radius; 0 is unused

// Offset of a vertex of a plant in world space. "bend" is how far it can give way: 0 at
// the root, its height above the root for the tip.
vec3 PushPlant( const in vec3 position, float bend )
{
	vec2 push = vec2( 0.0 );

	for( int i = 0; i < MAX_PUSHERS; i++ )
	{
		float radius = u_Pushers[i].w;
		if( radius <= 0.0 )
			continue;

		vec2 away = position.xy - u_Pushers[i].xy;
		float dist = length( away );
		float height = position.z - u_Pushers[i].z;
		if( dist >= radius || height < -24.0 || height > 80.0 )
			continue;

		float force = 1.0 - dist / radius;
		push += away / max( dist, 0.5 ) * ( force * ( 2.0 - force ));
	}

	float amount = length( push );
	if( amount > 1.0 )
		push /= amount;
	amount = min( amount, 1.0 );

	// what goes aside also goes down
	return vec3( push * bend * 0.8, -bend * amount * 0.45 );
}

// Offset of a leaf which floats on water: it is pushed aside and dips a little.
vec3 PushFloating( const in vec3 position )
{
	vec3 offset = PushPlant( position, 1.0 );
	return vec3( offset.xy * 24.0, offset.z * 3.0 );
}

#endif//PUSHERS_H

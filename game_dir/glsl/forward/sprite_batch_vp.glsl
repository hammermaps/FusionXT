/*
sprite_batch_vp.glsl - many sprite and particle quads in one draw call, corners from a buffer
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "view_matrices.h"

// matches instance_t of gl_sprite_batch.cpp
struct quad_t
{
	vec4	corners[4];
	vec4	texcoords;	// u and v of the corner with 0 0, then of the one with 1 1
	vec4	params;		// shape, soft distance, age, random number
	uint	color;
	uint	data;		// slot of the texture, 256: adds light, 512: a sprite
	uint	unused0;
	uint	unused1;
};

layout( std430, binding = 0 ) readonly buffer Quads
{
	quad_t	quads[];
};

out vec4		var_TexCoord;
out vec4		var_Color;
flat out uint	var_Data;
flat out vec2	var_Params;

void main( void )
{
	// two triangles of the corners 0 1 2 3
	const int order[6] = int[6]( 0, 1, 2, 0, 2, 3 );
	const vec2 places[4] = vec2[4]( vec2( 0.0, 1.0 ), vec2( 0.0, 0.0 ), vec2( 1.0, 0.0 ), vec2( 1.0, 1.0 ));

	int quad = gl_VertexID / 6;
	int corner = order[gl_VertexID % 6];
	vec2 place = places[corner];
	vec4 texcoords = quads[quad].texcoords;

	var_TexCoord.x = place.x > 0.5 ? texcoords.z : texcoords.x;
	var_TexCoord.y = place.y > 0.5 ? texcoords.w : texcoords.y;
	var_TexCoord.zw = quads[quad].params.zw;
	var_Params = quads[quad].params.xy;
	var_Color = unpackUnorm4x8( quads[quad].color ).bgra;	// PackRGBA has blue in the lowest byte
	var_Data = quads[quad].data;
	gl_Position = view_ModelViewProjection * vec4( quads[quad].corners[corner].xyz, 1.0 );
}

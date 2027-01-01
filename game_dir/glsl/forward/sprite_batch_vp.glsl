/*
sprite_batch_vp.glsl - many sprite quads in one draw call, corners from a buffer
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "view_matrices.h"

struct sprite_t
{
	vec4	corners[4];
	uint	color;
	uint	data;	// slot of the texture, 256: adds light
	uint	unused0;
	uint	unused1;
};

layout( std430, binding = 0 ) readonly buffer Sprites
{
	sprite_t	sprites[];
};

out vec2		var_TexCoord;
out vec4		var_Color;
flat out uint	var_Data;

void main( void )
{
	// two triangles of the corners 0 1 2 3
	const int order[6] = int[6]( 0, 1, 2, 0, 2, 3 );
	const vec2 coords[4] = vec2[4]( vec2( 0.0, 1.0 ), vec2( 0.0, 0.0 ), vec2( 1.0, 0.0 ), vec2( 1.0, 1.0 ));

	int sprite = gl_VertexID / 6;
	int corner = order[gl_VertexID % 6];

	var_TexCoord = coords[corner];
	var_Color = unpackUnorm4x8( sprites[sprite].color );
	var_Data = sprites[sprite].data;
	gl_Position = view_ModelViewProjection * vec4( sprites[sprite].corners[corner].xyz, 1.0 );
}

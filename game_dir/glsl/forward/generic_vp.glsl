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

out vec4	var_Vertex;
out vec2	var_TexCoord;

void main( void )
{
	var_Vertex = vec4( attr_Position, 1.0 );

	var_TexCoord = attr_TexCoord0.xy;

	gl_Position = view_ModelViewProjection * vec4( attr_Position, 1.0 );
}
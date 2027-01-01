/*
foliage_capture_vp.glsl - draws a model into the texture of its impostor
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "view_matrices.h"
in vec3	attr_Position;
in vec3	attr_Normal;
in vec2	attr_TexCoord0;

out vec2	var_TexDiffuse;
out vec3	var_Normal;

void main( void )
{
	gl_Position = view_ModelViewProjection * vec4( attr_Position, 1.0 );
	var_TexDiffuse = attr_TexCoord0;
	var_Normal = attr_Normal;
}

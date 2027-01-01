/*
model_shadow_vp.glsl - shadows of moving objects in the light of the map
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "view_matrices.h"
in vec3		attr_Position;

uniform vec3	u_ViewOrigin;

out vec3	var_Ray;

void main( void )
{
	var_Ray = attr_Position - u_ViewOrigin;
	gl_Position = view_ModelViewProjection * vec4( attr_Position, 1.0 );
}

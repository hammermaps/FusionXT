/*
model_shadow_vp.glsl - shadows of moving objects in the light of the map
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "view_matrices.h"
uniform vec3	u_ViewOrigin;

out vec3	var_Ray;

void main( void )
{
	var_Ray = gl_Vertex.xyz - u_ViewOrigin;
	gl_Position = view_ModelViewProjection * gl_Vertex;
}

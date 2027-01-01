/*
sky_depth_vp.glsl - sky faces become the far distance again
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "view_matrices.h"

in vec3		attr_Position;

// the same depth as the pass which wrote the faces (forward/immediate_vp.glsl)
invariant gl_Position;

void main( void )
{
	gl_Position = view_ModelViewProjection * vec4( attr_Position, 1.0 );
}

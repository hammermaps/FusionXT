/*
sky_depth_vp.glsl - sky faces become the far distance again
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

void main( void )
{
	// the same depth as the fixed function pass which wrote the faces
	gl_Position = ftransform();
}

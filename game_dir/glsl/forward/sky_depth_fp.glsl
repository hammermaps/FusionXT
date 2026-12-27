/*
sky_depth_fp.glsl - sky faces become the far distance again
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

uniform sampler2D		u_DepthMap;
uniform vec2		u_ScreenSizeInv;

void main( void )
{
	float depth = texture2D( u_DepthMap, gl_FragCoord.xy * u_ScreenSizeInv ).r;

	// something in front of the sky keeps its depth. The faces are huge and the depth of the two
	// passes is not exactly the same, so allow one percent of the distance (1 - z is about near / distance)
	// and the change of depth from pixel to pixel, which is large where a face is seen edge-on
	if( abs( depth - gl_FragCoord.z ) > max(( 1.0 - gl_FragCoord.z ) * 0.01, 0.000002 ) + 2.0 * fwidth( gl_FragCoord.z ))
		discard;

	gl_FragColor = vec4( 0.0 );
	gl_FragDepth = 1.0;
}

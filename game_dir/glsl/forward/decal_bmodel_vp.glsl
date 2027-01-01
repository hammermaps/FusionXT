/*
decal_bmodel_vp.glsl - vertex uber shader for bmodel decals
Copyright (C) 2015 Uncle Mike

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
#include "const.h"
#include "mathlib.h"
#include "matrix.h"
#include "tnbasis.h"

in vec3	attr_Position;
in vec4	attr_TexCoord0;	// diffuse\terrain
in vec4	attr_TexCoord1;	// lightmap 0-1
in vec4	attr_TexCoord2;	// lightmap 2-3
in vec4	attr_LightStyles;

#if defined( PER_DRAW_LIGHTSTYLES )
uniform vec4	u_LightStyles;	// styles that a vertex can't index
#define LIGHTSTYLE_VALUE( n )	u_LightStyles[n]
#else
uniform float	u_LightStyleValues[MAX_LIGHTSTYLES];
#define LIGHTSTYLE_VALUE( n )	u_LightStyleValues[int( attr_LightStyles[n] )]
#endif
uniform vec3	u_ViewOrigin;	// already in modelspace
uniform mat4	u_ModelMatrix;
uniform mat4	u_ReflectMatrix;

out vec4	var_TexDiffuse;
out vec3	var_TexLight0;
out vec3	var_TexLight1;
out vec3	var_TexLight2;
out vec3	var_TexLight3;
out vec3	var_Normal;
centroid out vec3 	var_ViewDir;
centroid out vec3 	var_Position;

#if defined( PLANAR_REFLECTION )
out vec4	var_TexMirror;	// mirror coords
#endif

#if defined( REFLECTION_CUBEMAP )
centroid out mat3 	var_MatrixTBN;
#endif

void main( void )
{
	vec4 position = vec4( attr_Position, 1.0 );
	vec4 worldpos = u_ModelMatrix * position;

	gl_Position = view_ModelViewProjection * worldpos;
	gl_ClipVertex = view_ModelView * worldpos;

	// compute TBN
	mat3 tbn = ComputeTBN( u_ModelMatrix );
	vec3 N = tbn[2];

	// decal & surface scissor coords
	var_TexDiffuse = attr_TexCoord0;

	// setup lightstyles
#if defined( APPLY_STYLE0 )
	var_TexLight0.xy = attr_TexCoord1.xy;
	var_TexLight0.z = LIGHTSTYLE_VALUE( 0 );
#endif

#if defined( APPLY_STYLE1 )
	var_TexLight1.xy = attr_TexCoord1.zw;
	var_TexLight1.z = LIGHTSTYLE_VALUE( 1 );
#endif

#if defined( APPLY_STYLE2 )
	var_TexLight2.xy = attr_TexCoord2.xy;
	var_TexLight2.z = LIGHTSTYLE_VALUE( 2 );
#endif

#if defined( APPLY_STYLE3 )
	var_TexLight3.xy = attr_TexCoord2.zw;
	var_TexLight3.z = LIGHTSTYLE_VALUE( 3 );
#endif
	vec3 V = ( u_ViewOrigin - worldpos.xyz );
	// transform viewdir into tangent space
	var_ViewDir = V * tbn;
	var_Normal = N * tbn;
	var_Position = worldpos.xyz;

#if defined( PLANAR_REFLECTION )
	var_TexMirror = ( Mat4Texture( 0.5 ) * u_ReflectMatrix ) * worldpos;
#endif

#if defined( REFLECTION_CUBEMAP )
	var_MatrixTBN = tbn;
#endif
}
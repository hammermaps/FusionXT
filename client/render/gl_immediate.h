/*
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "gl_export.h"
#include "vector.h"

struct dvert_s;

// Replaces glBegin/glEnd: the corners are collected and drawn from a streamed buffer with one call. Shaders get
// them as attr_Position, attr_TexCoord0, attr_Normal and attr_LightColor (the color). Without a bound shader
// forward/immediate draws texture times color.
void GL_ImmBegin( GLenum mode );
void GL_ImmTexCoord2f( float s, float t );
void GL_ImmTexCoord3f( float s, float t, float r );
void GL_ImmTexCoord4f( float s, float t, float r, float q );
void GL_ImmNormal3fv( const float *normal );
void GL_ImmColor4f( float r, float g, float b, float a );
void GL_ImmColor4ub( unsigned char r, unsigned char g, unsigned char b, unsigned char a );
void GL_ImmVertex2f( float x, float y );
void GL_ImmVertex3f( float x, float y, float z );
void GL_ImmVertex3fv( const float *v );
void GL_ImmEnd( void );

// triangles of a studio or brush decal: elements index the vertices
void GL_ImmDecalTriangles( const dvert_s *verts, const unsigned short *elems, int numElems );
// the same with position and decal coordinates only, shade is TEXCOORD1 of all corners
void GL_ImmDecalShade( const dvert_s *verts, const unsigned short *elems, int numElems, const float *shade );

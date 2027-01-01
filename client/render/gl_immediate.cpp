/*
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "gl_local.h"
#include "gl_decals.h"
#include "gl_immediate.h"
#include <stddef.h>
#include <vector>

namespace
{
	struct Corner
	{
		float	position[3];
		float	texcoord[4];
		float	normal[3];
	};

	// one vertex array per layout, the buffer is filled again for every draw
	struct Stream
	{
		GLuint	vao = 0;
		GLuint	buffer = 0;
	};

	Stream g_corners, g_shaderCorners, g_decals, g_decalShade;
	std::vector<Corner> g_batch;
	std::vector<dvert_t> g_decalBatch;
	Corner g_current = {{ 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 1.0f }};
	GLenum g_mode = GL_TRIANGLES;

	void Attribute( GLuint index, GLint size, GLenum type, size_t stride, size_t offset )
	{
		pglVertexAttribPointerARB( index, size, type, GL_FALSE, GLsizei( stride ), reinterpret_cast<const void *>( offset ));
		pglEnableVertexAttribArrayARB( index );
	}

	// binds the array of the stream, new ones call setup, and uploads the data
	template<typename Setup>
	GLint Bind( Stream &stream, const void *data, size_t size, Setup setup )
	{
		GLint previous = 0;
		pglGetIntegerv( GL_VERTEX_ARRAY_BINDING, &previous );

		const bool create = !stream.vao;
		if( create )
		{
			pglGenVertexArrays( 1, &stream.vao );
			pglGenBuffersARB( 1, &stream.buffer );
		}
		pglBindVertexArray( stream.vao );
		pglBindBufferARB( GL_ARRAY_BUFFER_ARB, stream.buffer );
		// a new store each time, the draws before may still read the old one
		pglBufferDataARB( GL_ARRAY_BUFFER_ARB, size, data, GL_STREAM_DRAW_ARB );
		if( create )
			setup();
		pglBindBufferARB( GL_ARRAY_BUFFER_ARB, 0 );
		return previous;
	}

	void Push( float x, float y, float z )
	{
		g_current.position[0] = x;
		g_current.position[1] = y;
		g_current.position[2] = z;
		g_batch.push_back( g_current );
	}
}

void GL_ImmBegin( GLenum mode )
{
	g_mode = mode;
	g_batch.clear();
}

void GL_ImmTexCoord2f( float s, float t )
{
	GL_ImmTexCoord4f( s, t, 0.0f, 1.0f );
}

void GL_ImmTexCoord3f( float s, float t, float r )
{
	GL_ImmTexCoord4f( s, t, r, 1.0f );
}

void GL_ImmTexCoord4f( float s, float t, float r, float q )
{
	g_current.texcoord[0] = s;
	g_current.texcoord[1] = t;
	g_current.texcoord[2] = r;
	g_current.texcoord[3] = q;
}

void GL_ImmNormal3fv( const float *normal )
{
	g_current.normal[0] = normal[0];
	g_current.normal[1] = normal[1];
	g_current.normal[2] = normal[2];
}

void GL_ImmVertex2f( float x, float y )
{
	Push( x, y, 0.0f );
}

void GL_ImmVertex3f( float x, float y, float z )
{
	Push( x, y, z );
}

void GL_ImmVertex3fv( const float *v )
{
	Push( v[0], v[1], v[2] );
}

void GL_ImmEnd( void )
{
	if( g_batch.empty( ))
		return;

	// Shaders read the vertex attributes, the fixed pipeline the classic arrays. Never both at once: NVIDIA lets
	// them share places, an enabled normal attribute would be taken for the color.
	GLint program = 0, previous = 0;
	pglGetIntegerv( GL_CURRENT_PROGRAM, &program );
	const size_t size = g_batch.size() * sizeof( Corner );

	if( program )
	{
		previous = Bind( g_shaderCorners, g_batch.data(), size, []()
		{
			Attribute( ATTR_INDEX_POSITION, 3, GL_FLOAT, sizeof( Corner ), offsetof( Corner, position ));
			Attribute( ATTR_INDEX_TEXCOORD0, 4, GL_FLOAT, sizeof( Corner ), offsetof( Corner, texcoord ));
			Attribute( ATTR_INDEX_NORMAL, 3, GL_FLOAT, sizeof( Corner ), offsetof( Corner, normal ));
		});
	}
	else
	{
		previous = Bind( g_corners, g_batch.data(), size, []()
		{
			pglVertexPointer( 3, GL_FLOAT, sizeof( Corner ), reinterpret_cast<const void *>( offsetof( Corner, position )));
			pglTexCoordPointer( 4, GL_FLOAT, sizeof( Corner ), reinterpret_cast<const void *>( offsetof( Corner, texcoord )));
			pglNormalPointer( GL_FLOAT, sizeof( Corner ), reinterpret_cast<const void *>( offsetof( Corner, normal )));
			pglEnableClientState( GL_VERTEX_ARRAY );
			pglEnableClientState( GL_TEXTURE_COORD_ARRAY );
			pglEnableClientState( GL_NORMAL_ARRAY );
		});
	}
	pglDrawArrays( g_mode, 0, GLsizei( g_batch.size( )));
	pglBindVertexArray( previous );
}

void GL_ImmDecalTriangles( const dvert_t *verts, const unsigned short *elems, int numElems )
{
	if( numElems <= 0 )
		return;

	g_decalBatch.clear();
	for( int i = 0; i < numElems; ++i )
		g_decalBatch.push_back( verts[elems[i]] );

	const GLint previous = Bind( g_decals, g_decalBatch.data(), g_decalBatch.size() * sizeof( dvert_t ), []()
	{
		const size_t stride = sizeof( dvert_t );
		Attribute( ATTR_INDEX_TANGENT, 4, GL_FLOAT, stride, offsetof( dvert_t, tangent ));
		Attribute( ATTR_INDEX_BINORMAL, 4, GL_FLOAT, stride, offsetof( dvert_t, binormal ));
		Attribute( ATTR_INDEX_NORMAL, 4, GL_FLOAT, stride, offsetof( dvert_t, normal ));
		Attribute( ATTR_INDEX_TEXCOORD0, 4, GL_FLOAT, stride, offsetof( dvert_t, stcoord0 ));
		Attribute( ATTR_INDEX_TEXCOORD1, 4, GL_FLOAT, stride, offsetof( dvert_t, lmcoord0 ));
		Attribute( ATTR_INDEX_TEXCOORD2, 4, GL_FLOAT, stride, offsetof( dvert_t, lmcoord1 ));
		Attribute( ATTR_INDEX_LIGHT_STYLES, 4, GL_UNSIGNED_BYTE, stride, offsetof( dvert_t, styles ));
		Attribute( ATTR_INDEX_POSITION, 3, GL_FLOAT, stride, offsetof( dvert_t, vertex ));
	});
	pglDrawArrays( GL_TRIANGLES, 0, GLsizei( g_decalBatch.size( )));
	pglBindVertexArray( previous );
}

void GL_ImmDecalShade( const dvert_t *verts, const unsigned short *elems, int numElems, const float *shade )
{
	if( numElems <= 0 )
		return;

	g_decalBatch.clear();
	for( int i = 0; i < numElems; ++i )
		g_decalBatch.push_back( verts[elems[i]] );

	const GLint previous = Bind( g_decalShade, g_decalBatch.data(), g_decalBatch.size() * sizeof( dvert_t ), []()
	{
		Attribute( ATTR_INDEX_TEXCOORD0, 4, GL_FLOAT, sizeof( dvert_t ), offsetof( dvert_t, stcoord0 ));
		Attribute( ATTR_INDEX_POSITION, 3, GL_FLOAT, sizeof( dvert_t ), offsetof( dvert_t, vertex ));
	});
	// not enabled as an array, all corners read the current value
	pglVertexAttrib4fvARB( ATTR_INDEX_TEXCOORD1, shade );
	pglDrawArrays( GL_TRIANGLES, 0, GLsizei( g_decalBatch.size( )));
	pglBindVertexArray( previous );
}

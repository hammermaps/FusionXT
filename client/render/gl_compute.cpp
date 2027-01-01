/*
gl_compute.cpp - compute programs, and plain programs with fixed locations and bindings
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "gl_local.h"
#include "utils.h"
#include "gl_compute.h"
#include <initializer_list>
#include <utility>

static GLuint CompileStage( const char *filename, GLenum type )
{
	int length = 0;
	char *source = (char *)gEngfuncs.COM_LoadFile( (char *)filename, 5, &length );

	if( !source )
	{
		ALERT( at_error, "couldn't load %s\n", filename );
		return 0;
	}

	const GLuint shader = pglCreateShader( type );
	const char *text = source;
	const GLint size = length;
	GLint compiled = 0;

	pglShaderSource( shader, 1, &text, &size );
	pglCompileShader( shader );
	pglGetShaderiv( shader, GL_COMPILE_STATUS, &compiled );
	gEngfuncs.COM_FreeFile( source );

	if( !compiled )
	{
		char log[2048] = "";
		pglGetShaderInfoLog( shader, sizeof( log ), NULL, log );
		ALERT( at_error, "couldn't compile %s:\n%s\n", filename, log );
		pglDeleteShader( shader );
		return 0;
	}
	return shader;
}

static GLuint LinkStages( std::initializer_list<std::pair<const char *, GLenum>> stages )
{
	const GLuint program = pglCreateProgram();
	const char *name = "";
	bool complete = true;

	for( const auto &stage : stages )
	{
		name = stage.first;
		const GLuint shader = CompileStage( stage.first, stage.second );
		if( shader )
		{
			pglAttachShader( program, shader );
			pglDeleteShader( shader );	// lives as long as the program
		}
		else complete = false;
	}

	GLint linked = 0;
	if( complete )
	{
		pglLinkProgram( program );
		pglGetProgramiv( program, GL_LINK_STATUS, &linked );
		if( !linked )
		{
			char log[2048] = "";
			pglGetProgramInfoLog( program, sizeof( log ), NULL, log );
			ALERT( at_error, "couldn't link %s:\n%s\n", name, log );
		}
	}

	if( !linked )
	{
		pglDeleteProgram( program );
		return 0;
	}
	return program;
}

GLuint GL_LoadComputeProgram( const char *filename )
{
	return LinkStages( { { filename, GL_COMPUTE_SHADER } } );
}

GLuint GL_LoadPlainProgram( const char *vertexFile, const char *fragmentFile )
{
	return LinkStages( { { vertexFile, GL_VERTEX_SHADER_ARB }, { fragmentFile, GL_FRAGMENT_SHADER_ARB } } );
}

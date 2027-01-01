/*
gl_compute.h - compute programs, and plain programs with fixed locations and bindings
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#ifndef GL_COMPUTE_H
#define GL_COMPUTE_H

#include "gl_local.h"

// For passes which need no variants: the source is one file without includes, all
// locations and bindings are written in it (layout), so nothing is looked up.
// Both return 0 and print the log if the program can't be built.
GLuint GL_LoadComputeProgram( const char *filename );
GLuint GL_LoadPlainProgram( const char *vertexFile, const char *fragmentFile );

#endif

/*
gl_gpu_particles.h - sparks simulated on the graphics card
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#ifndef GL_GPU_PARTICLES_H
#define GL_GPU_PARTICLES_H

#include "vector.h"

// a burst of sparks
struct spark_burst_t
{
	Vector	origin;
	Vector	normal = Vector( 0.0f, 0.0f, 0.0f );	// zero: to all sides
	int		count = 1;
	float	speed = 200.0f;		// units per second, each spark differs
	float	focus = 0.8f;		// how closely they keep to the normal
	float	life = 2.0f;		// the longest, at most 2 seconds
	float	gravity = 400.0f;	// negative: they rise
	float	width = 1.0f;		// factor
	Vector	color = Vector( 0.0f, 0.0f, 0.0f );	// zero: glowing metal, which cools down to red
};

// r_gpu_particles and compute shaders
bool R_GpuParticlesEnabled( void );
void R_EmitGpuSparks( const spark_burst_t &burst );
// hot sparks which fly away from a surface
void R_EmitGpuSparks( const Vector &origin, const Vector &normal, int count, float speed );
// once per view, after the opaque scene: moves the sparks, they bounce off what the depth buffer shows
void R_UpdateGpuParticles( void );
// with the transparent things
void R_DrawGpuParticles( void );
void R_ClearGpuParticles( void );
void R_GpuSparksTest_f( void );

#endif

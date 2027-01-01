/*
gl_gpu_particles.h - sparks simulated on the graphics card
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#ifndef GL_GPU_PARTICLES_H
#define GL_GPU_PARTICLES_H

#include "vector.h"

// false without r_gpu_particles or compute shaders, then the caller draws its own particles
bool R_GpuParticlesEnabled( void );
// count sparks which fly away from a surface
void R_EmitGpuSparks( const Vector &origin, const Vector &normal, int count, float speed );
// once per view, after the opaque scene: moves the sparks, they bounce off what the depth buffer shows
void R_UpdateGpuParticles( void );
// with the transparent things
void R_DrawGpuParticles( void );
void R_ClearGpuParticles( void );
void R_GpuSparksTest_f( void );

#endif

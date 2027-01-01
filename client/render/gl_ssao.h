/*
gl_ssao.h - ambient occlusion in screen space
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#ifndef GL_SSAO_H
#define GL_SSAO_H

// right after R_DrawSkyDepth: sky faces have a depth until the end of the scene and must not be darkened
void R_CaptureSkyForOcclusion( void );
// darkens corners and contact lines of the opaque scene (r_ssao)
void R_RenderAmbientOcclusion( void );

#endif

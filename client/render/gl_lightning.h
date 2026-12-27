/*
gl_lightning.h - strokes of lightning from the weather and the maps
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "lightning_params.h"

void Lightning_Clear( void );
void Lightning_Start( const lightning_params_t &params );
// plays the thunder when it arrives, once per frame
void Lightning_Think( void );
void Lightning_AddLights( void );	// part of the effect lights
void Lightning_AddToDrawList( void );

/*
gl_energywave.h - the wall of energy of env_energywave
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "vector.h"

void EnergyWave_Clear( void );
// height: of a wall on the origin, 0: a sphere. color: 0 - 255, opacity: 0 - 1, column: height of the pillar of light
void EnergyWave_Start( const Vector &origin, float radius, float speed, float height, const Vector &color, float opacity, float column );
void EnergyWave_AddLights( void );	// part of the effect lights
void EnergyWave_AddToDrawList( void );

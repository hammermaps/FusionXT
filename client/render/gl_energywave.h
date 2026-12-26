/*
gl_energywave.h - the wall of energy of env_energywave
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "energywave_params.h"

void EnergyWave_Clear( void );
void EnergyWave_Start( const energywave_params_t &params );
void EnergyWave_AddLights( void );	// part of the effect lights
void EnergyWave_AddToDrawList( void );

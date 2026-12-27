/*
lightning_params.h - a stroke of lightning and the fire it leaves, server to client
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "vector.h"

#define LIGHTNING_BOLT		1	// the stroke, its light and its thunder
#define LIGHTNING_FIRE		2	// flames and smoke on the ground

struct lightning_params_t
{
	Vector	ground;		// where it hits
	Vector	top;		// where it comes from
	int		parts;		// LIGHTNING_*
	float	fireTime;	// seconds the ground still burns
	float	energy;		// 1 = a usual one, small below 0.7, huge from 2
	int		seed;
};

/*
 * What an env_energywave tells the client about one wave.
 * Copyright (C) 2026 PrimeXT contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once
#include "vector.h"

enum { ENERGYWAVE_GREEN, ENERGYWAVE_BLUE, ENERGYWAVE_VIOLET, ENERGYWAVE_AMBER, ENERGYWAVE_STYLES };
enum { ENERGYWAVE_DOME, ENERGYWAVE_WALL, ENERGYWAVE_DIRECTED, ENERGYWAVE_SHAPES };

// parts which can be switched off
#define ENERGYWAVE_NO_LIGHTNING	1
#define ENERGYWAVE_NO_SPARKS	2
#define ENERGYWAVE_NO_ECHOES	4
#define ENERGYWAVE_NO_RING	8	// on the floor
#define ENERGYWAVE_NO_FOG	16	// inside a large one

struct energywave_params_t
{
	Vector	origin;
	Vector	color;		// 0 - 1
	float	radius = 1000.0f;
	float	speed = 700.0f;
	float	height = 192.0f;	// of a wall
	float	opacity = 1.0f;
	float	column = 0.0f;		// height of the pillar, 0: none
	float	spin = 0.5f;		// of the pillar, turns a second, negative: the other way
	float	orb = 0.0f;		// radius of a ball of energy over the centre, 0: none
	float	core = 0.0f;		// radius of the glow in the centre, 0: none
	float	dust = 1.0f;
	float	fog = 1.0f;		// on the ground inside a large one, in its colour
	float	light = 1.0f;
	float	spread = 35.0f;		// half angle of a directed wave, degrees
	float	pitch = 0.0f;		// its direction, degrees
	float	yaw = 0.0f;
	int	style = ENERGYWAVE_GREEN;
	int	shape = ENERGYWAVE_DOME;
	int	parts = 0;		// ENERGYWAVE_NO_*
	bool	tinted = false;		// an own colour: the green textures take it
};

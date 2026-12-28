/*
airdust_params.h - sand and dust in the air (env_airdust)
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/
#pragma once

#include "vector.h"

struct airdust_params_t
{
	float	density = 0.0f;		// 0 - 1, 0: none
	Vector	color = Vector( 0.7f, 0.58f, 0.45f );	// 0 - 1
	float	windX = 0.0f, windY = 0.0f;	// units per second
	float	size = 1.0f;		// of the motes
	bool	indoors = false;	// seen below roofs as well
};

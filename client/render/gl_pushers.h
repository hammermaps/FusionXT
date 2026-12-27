/*
gl_pushers.h - players and monsters which push plants aside
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

#define MAX_PUSHERS	8	// must match pushers.h

// four values for each of the nearest ones: position of the feet and radius
const float *R_GetPushers( void );

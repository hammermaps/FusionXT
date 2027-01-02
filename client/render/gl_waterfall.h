/*
gl_waterfall.h - water that falls from an edge
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/
#pragma once

#include "render_api/renderer_types.h"

void R_WaterfallsNewMap( void );
void R_SetWaterfall( const waterfall_t &params );
// after the transparent list, with the weather
void R_DrawWaterfalls( void );

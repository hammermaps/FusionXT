/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "hud.h"
#include "utils.h"
#include "hud_config.h"
#include "hud_text.h"
#include <string>

// drawing shared by the panels of the HUD (objectives, dialogues)

inline float Clamp01( float value )
{
	return value < 0.0f ? 0.0f : value > 1.0f ? 1.0f : value;
}

inline void Fill( int x, int y, int width, int height, const hud_color_t &color, float alpha )
{
	if( width > 0 && height > 0 && alpha > 0.0f )
		gEngfuncs.pfnFillRGBABlend( x, y, width, height, color.rgb[0], color.rgb[1], color.rgb[2], (int)Q_min( alpha, 255.0f ));
}

inline void Text( int x, int y, const std::string &text, const hud_color_t &color, float fade )
{
	int r = color.rgb[0], g = color.rgb[1], b = color.rgb[2];
	ScaleColors( r, g, b, (int)( 255 * Clamp01( fade )));
	HudText_Draw( x, y, text, r, g, b );
}

// solid on the left, fading out to the right, with cut corners on the right side
inline void Panel( int x, int y, int width, int height, int cut, const hud_color_t &color, float alpha )
{
	const int STEPS = 24;
	const int solid = width / 2;
	for( int row = 0; row < height; row++ )
	{
		const int edge = Q_max( cut - row, cut - ( height - 1 - row ));
		const int end = width - Q_max( edge, 0 );
		Fill( x, y + row, Q_min( solid, end ), 1, color, alpha );
		for( int step = 0; step < STEPS; step++ )
		{
			const int from = solid + ( width - solid ) * step / STEPS;
			const int to = Q_min( solid + ( width - solid ) * ( step + 1 ) / STEPS, end );
			Fill( x + from, y + row, to - from, 1, color, alpha * ( 1.0f - 0.75f * ( step + 1 ) / STEPS ));
		}
	}
}

// a line which fades to the right
inline void Rule( int x, int y, int width, int height, const hud_color_t &color, float alpha )
{
	const int STEPS = 16;
	for( int step = 0; step < STEPS; step++ )
		Fill( x + width * step / STEPS, y, width * ( step + 1 ) / STEPS - width * step / STEPS, height, color, alpha * ( 1.0f - (float)step / STEPS ));
}

// the look of the main menu: dark rounded boxes with an orange frame
inline const hud_color_t MENU_ORANGE = {{ 255, 138, 36 }};
inline const hud_color_t MENU_LIGHT = {{ 255, 214, 150 }};
inline const hud_color_t MENU_BACK = {{ 8, 8, 14 }};
inline const hud_color_t MENU_WHITE = {{ 235, 235, 235 }};

// pixels a row of a rounded box starts further in
inline int MenuInset( int row, int height, int radius )
{
	const int edge = Q_min( row, height - 1 - row );
	if( edge >= radius )
		return 0;
	const float up = radius - edge - 0.5f;
	return radius - (int)( sqrt( Q_max( radius * radius - up * up, 0.0f )) + 0.5f );
}

// chosen: the thick bright frame of the menu entry under the mouse
inline void MenuBox( int x, int y, int width, int height, float alpha, bool chosen, const hud_color_t &frame = MENU_ORANGE )
{
	const int radius = Q_min( Q_max( HudText_LineHeight() / 3, 4 ), height / 2 );
	const int line = chosen ? 2 : 1;
	const float strength = chosen ? 255.0f : 110.0f;

	for( int row = 0; row < height; row++ )
	{
		const int inset = MenuInset( row, height, radius );
		const int left = x + inset, size = width - inset * 2;
		if( row < line || row >= height - line )
		{
			Fill( left, y + row, size, 1, frame, strength );
			continue;
		}
		// the sides, along the curve as wide as it moves from row to row
		const int next = MenuInset( row < height / 2 ? row - 1 : row + 1, height, radius );
		const int side = Q_max( next - inset, line );
		Fill( left, y + row, side, 1, frame, strength );
		Fill( left + side, y + row, size - side * 2, 1, MENU_BACK, alpha );
		Fill( left + size - side, y + row, side, 1, frame, strength );
	}
}

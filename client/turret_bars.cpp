/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "hud_panel.h"
#include "const.h"
#include "com_model.h"
#include "fx_flags.h"
#include "render_api/renderer_public.h"
#include "turret_bars.h"

#define BAR_RANGE	1500.0f

struct turret_bar_t
{
	Vector	top;
	float	left;
};

static turret_bar_t g_bars[16];
static int g_numBars;

void TurretBars_Add( const cl_entity_s *ent )
{
	if( !FBitSet( ent->curstate.iuser1, CF_LIFEBAR ) || g_numBars >= (int)ARRAYSIZE( g_bars ))
		return;
	g_bars[g_numBars++] = { ent->origin + Vector( 0, 0, 56 ), bound( 0.0f, ent->curstate.iuser2 / (float)LIFEBAR_FULL, 1.0f ) };
}

void TurretBars_Draw( void )
{
	const cl_entity_t *player = gEngfuncs.GetLocalPlayer();
	for( int i = 0; i < g_numBars; i++ )
	{
		const float distance = player ? ( g_bars[i].top - player->origin ).Length() : 0.0f;
		Vector screen;
		if( distance > BAR_RANGE || !RendererAPI().WorldToScreen( g_bars[i].top, screen )
			|| fabs( screen.x ) > 1.0f || fabs( screen.y ) > 1.0f )
			continue;

		// smaller far away
		const int width = (int)bound( 36.0f, ScreenWidth * 12.0f / Q_max( distance, 1.0f ), ScreenWidth / 12.0f );
		const int height = Q_max( width / 12, 4 );
		const int x = (int)(( screen.x + 1.0f ) * 0.5f * ScreenWidth ) - width / 2;
		const int y = (int)(( 1.0f - screen.y ) * 0.5f * ScreenHeight ) - height;
		const hud_color_t back = {{ 0, 0, 0 }};
		const hud_color_t low = {{ 255, 60, 45 }};
		Fill( x - 1, y - 1, width + 2, height + 2, back, 170 );
		Fill( x, y, (int)( width * g_bars[i].left ), height, g_bars[i].left < 0.25f ? low : MENU_ORANGE, 230 );
	}
	g_numBars = 0;
}

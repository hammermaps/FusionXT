/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "hud_panel.h"
#include "parsemsg.h"
#include "coop_hud.h"
#include "hud_notes.h"

static int g_present, g_total, g_left;
static float g_age;		// since the last message, the server repeats it while it lasts
static float g_clock;

static int __MsgFunc_CoopExit( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	g_present = READ_BYTE();
	g_total = READ_BYTE();
	g_left = READ_SHORT();
	END_READ();
	g_age = 0.0f;
	return 1;
}

void CoopHud_Init( void )
{
	HOOK_MESSAGE( CoopExit );
}

void CoopHud_Reset( void )
{
	g_present = g_total = g_left = 0;
}

void CoopHud_Draw( float frameTime )
{
	g_clock += frameTime;
	g_age += frameTime;
	if( g_total <= 0 || g_age > 2.0f )
		return;

	const int line = HudText_LineHeight();
	const int pad = line / 2;
	std::string label = HudNotes_Text( "Players at the exit" ) + "  " + std::to_string( g_present ) + "/" + std::to_string( g_total );
	if( g_left > 0 )
		label += "  -  " + std::to_string( g_left ) + " s";

	const int mark = line / 2;
	const int marks = g_total * ( mark + 4 ) - 4;
	const int width = Q_max( HudText_Width( label ), marks ) + pad * 4;
	const int height = line + mark + pad * 2;
	const int x = ( ScreenWidth - width ) / 2;
	const int y = ScreenHeight / 8;

	MenuBox( x, y, width, height, 175, false );
	Text( x + ( width - HudText_Width( label )) / 2, y + pad / 2, label, MENU_WHITE, 1.0f );

	const float pulse = 0.5f + 0.5f * sin( g_clock * 4.0f );
	for( int i = 0; i < g_total; i++ )
	{
		const int markX = x + ( width - marks ) / 2 + i * ( mark + 4 );
		const bool there = i < g_present;
		Fill( markX, y + pad + line, mark, mark, there ? MENU_ORANGE : MENU_LIGHT, there ? 255.0f : 40.0f + 80.0f * pulse );
	}
}

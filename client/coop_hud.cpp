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

// survival: the living player a dead one looks at
struct watch_t
{
	bool		active;
	std::string	name, weapon;
	int		health, armor, clip, ammo, left;
	float		age;
};
static watch_t g_watch;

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

static int __MsgFunc_CoopWatch( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	g_watch.active = READ_BYTE() != 0;
	if( g_watch.active )
	{
		g_watch.name = READ_STRING();
		g_watch.health = READ_SHORT();
		g_watch.armor = READ_SHORT();
		g_watch.weapon = READ_STRING();
		g_watch.clip = READ_SHORT();
		g_watch.ammo = READ_SHORT();
		g_watch.left = READ_SHORT();
	}
	END_READ();
	g_watch.age = 0.0f;
	return 1;
}

void CoopHud_Init( void )
{
	HOOK_MESSAGE( CoopExit );
	HOOK_MESSAGE( CoopWatch );
}

bool CoopHud_IsWatching( void )
{
	return g_watch.active && g_watch.age <= 2.0f;
}

void CoopHud_Reset( void )
{
	g_present = g_total = g_left = 0;
	g_watch.active = false;
}

// a row with a label, a bar and its number
static void WatchBar( int x, int y, int width, const std::string &label, int value, const hud_color_t &color )
{
	const int line = HudText_LineHeight();
	const std::string number = std::to_string( value );
	const int labelWidth = width / 3, numberWidth = HudText_Width( "000" ) + line / 2;
	const int bar = width - labelWidth - numberWidth;

	Text( x, y, label, MENU_LIGHT, 1.0f );
	Fill( x + labelWidth, y + line / 3, bar, line / 3, MENU_LIGHT, 40.0f );
	Fill( x + labelWidth, y + line / 3, (int)( bar * Clamp01( value / 100.0f )), line / 3, color, 230.0f );
	Text( x + width - HudText_Width( number ), y, number, MENU_WHITE, 1.0f );
}

static void DrawWatch( void )
{
	if( !g_watch.active || g_watch.age > 2.0f )
		return;

	const int line = HudText_LineHeight();
	const int pad = line / 2;

	std::string title = HudNotes_Text( "Watching" ) + "  " + g_watch.name;
	const std::string back = g_watch.left > 0 ? HudNotes_Text( "back in" ) + " " + std::to_string( g_watch.left ) + " s"
		: HudNotes_Text( "back next round" );
	const std::string hint = HudNotes_Text( "Attack buttons: other player" );

	std::string weapon = g_watch.weapon.compare( 0, 7, "weapon_" ) ? g_watch.weapon : g_watch.weapon.substr( 7 );
	for( char &c : weapon )
		c = c == '_' ? ' ' : c;
	std::string ammo;
	if( g_watch.clip >= 0 )
		ammo = std::to_string( g_watch.clip ) + " / " + std::to_string( g_watch.ammo );
	else if( g_watch.ammo >= 0 )
		ammo = std::to_string( g_watch.ammo );

	const int inner = Q_max( Q_max( HudText_Width( title ) + HudText_Width( back ) + line * 2, HudText_Width( hint )),
		ScreenWidth / 4 );
	const int width = inner + pad * 4;
	const int height = line * 5 + pad * 3;
	const int x = ( ScreenWidth - width ) / 2;
	const int y = ScreenHeight - height - line * 3;
	const int left = x + pad * 2;

	MenuBox( x, y, width, height, 175, false );
	Text( left, y + pad / 2, title, MENU_ORANGE, 1.0f );
	Text( left + inner - HudText_Width( back ), y + pad / 2, back, MENU_LIGHT, 1.0f );
	Rule( left, y + pad / 2 + line + pad / 4, inner, 1, MENU_ORANGE, 160.0f );

	int row = y + pad + line;
	WatchBar( left, row, inner, HudNotes_Text( "Health" ), g_watch.health,
		g_watch.health > 30 ? MENU_ORANGE : hud_color_t{{ 230, 50, 40 }} );
	WatchBar( left, row += line, inner, HudNotes_Text( "Armor" ), g_watch.armor, MENU_LIGHT );
	row += line;
	Text( left, row, weapon.empty() ? "-" : weapon, MENU_WHITE, 1.0f );
	Text( left + inner - HudText_Width( ammo ), row, ammo, MENU_WHITE, 1.0f );
	Text( left, row + line + pad / 2, hint, MENU_LIGHT, 0.6f );
}

void CoopHud_Draw( float frameTime )
{
	g_clock += frameTime;
	g_age += frameTime;
	g_watch.age += frameTime;
	DrawWatch();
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

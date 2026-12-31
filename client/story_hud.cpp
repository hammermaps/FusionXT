/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "hud_panel.h"
#include "parsemsg.h"
#include "story_hud.h"
#include "hud_notes.h"
#include <algorithm>
#include <vector>

static const hud_color_t STORY_RED = {{ 255, 60, 45 }};
static bool g_active;

static int __MsgFunc_StoryHud( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	g_active = READ_BYTE() != 0;
	END_READ();
	gEngfuncs.Con_DPrintf( "story hud: %s\n", g_active ? "on" : "off" );
	return 1;
}

void StoryHud_Init( void )
{
	HOOK_MESSAGE( StoryHud );
}

void StoryHud_Reset( void )
{
	g_active = false;
}

bool StoryHud_Active( void )
{
	return g_active;
}

static int DigitWidth( void )
{
	return gHUD.GetSpriteRect( gHUD.m_HUD_number_0 ).right - gHUD.GetSpriteRect( gHUD.m_HUD_number_0 ).left;
}

// the large figures of the HUD, three places, in the colour of the panel
static void Number( int x, int y, int value, const hud_color_t &color )
{
	gHUD.DrawHudNumber( x, y, DHN_3DIGITS | DHN_DRAWZERO, bound( 0, value, 999 ), color.rgb[0], color.rgb[1], color.rgb[2] );
}

void StoryHud_DrawVitals( int health, int armor )
{
	const int line = HudText_LineHeight();
	const int pad = line / 2;
	const int figures = DigitWidth() * 3;
	const int barWidth = line * 8;
	const int row = Q_max( gHUD.m_iFontHeight, line + Q_max( line / 3, 4 )) + pad / 2;
	const int width = pad * 3 + barWidth + figures;
	const int height = row * 2 + pad * 2;
	const int x = pad * 2;
	const int y = ScreenHeight - height - pad * 2;

	const hud_color_t &healthColor = health > 25 ? MENU_ORANGE : STORY_RED;
	MenuBox( x, y, width, height, 175, false, health > 25 ? MENU_ORANGE : STORY_RED );

	const struct { const char *label; int value; const hud_color_t &color; } rows[] =
	{
		{ "Health", health, healthColor },
		{ "Armor", armor, MENU_LIGHT },
	};
	int rowY = y + pad;
	for( const auto &entry : rows )
	{
		const int barHeight = Q_max( line / 3, 4 );
		Text( x + pad, rowY, HudNotes_Text( entry.label ), MENU_WHITE, 1.0f );
		Fill( x + pad, rowY + line, barWidth, barHeight, MENU_WHITE, 45 );
		Fill( x + pad, rowY + line, (int)( barWidth * Clamp01( entry.value / 100.0f )), barHeight, entry.color, 255 );
		Number( x + pad * 2 + barWidth, rowY + ( row - pad / 2 - gHUD.m_iFontHeight ) / 2, entry.value, entry.color );
		rowY += row;
	}
}

void StoryHud_DrawAmmo( const char *weapon, int clip, int reserve, int second )
{
	const int line = HudText_LineHeight();
	const int pad = line / 2;
	const int figures = DigitWidth() * 3;

	std::string name = weapon;
	if( name.rfind( "weapon_", 0 ) == 0 )
		name.erase( 0, 7 );
	if( !name.empty( ))
		name[0] = (char)toupper( (unsigned char)name[0] );

	const int rowWidth = figures * 2 + pad;
	const int width = Q_max( rowWidth, HudText_Width( name )) + pad * 2;
	const int height = pad * 2 + line + gHUD.m_iFontHeight + ( second >= 0 ? line + pad / 2 : 0 );
	const int x = ScreenWidth - width - pad * 2;
	const int y = ScreenHeight - height - pad * 2;
	const bool empty = ( clip >= 0 ? clip : reserve ) <= 0;

	MenuBox( x, y, width, height, 175, false, empty ? STORY_RED : MENU_ORANGE );
	Text( x + pad, y + pad, name, MENU_WHITE, 1.0f );

	const int numberY = y + pad + line;
	const int right = x + width - pad;
	if( clip >= 0 )
	{
		Number( right - rowWidth, numberY, clip, empty ? STORY_RED : MENU_ORANGE );
		Fill( right - figures - pad / 2, numberY, 2, gHUD.m_iFontHeight, MENU_LIGHT, 150 );
		Number( right - figures, numberY, reserve, MENU_LIGHT );
	}
	else Number( right - figures, numberY, reserve, empty ? STORY_RED : MENU_ORANGE );

	if( second >= 0 )
	{
		const std::string text = HudNotes_Text( "Secondary" ) + "  " + std::to_string( second );
		Text( right - HudText_Width( text ), numberY + gHUD.m_iFontHeight + pad / 2, text, MENU_LIGHT, 1.0f );
	}
}

void StoryHud_DrawScores( bool teamplay )
{
	std::vector<int> players;
	for( int i = 1; i < MAX_PLAYERS; i++ )
	{
		if( g_PlayerInfoList[i].name )
			players.push_back( i );
	}

	// teams stay together, the best first within them
	std::stable_sort( players.begin(), players.end(), [teamplay]( int a, int b )
	{
		const extra_player_info_t &first = g_PlayerExtraInfo[a], &other = g_PlayerExtraInfo[b];
		const int team = teamplay ? Q_stricmp( first.teamname, other.teamname ) : 0;
		if( team )
			return team < 0;
		return first.frags != other.frags ? first.frags > other.frags : first.deaths < other.deaths;
	});

	int teams = 0;
	for( size_t i = 0; teamplay && i < players.size(); i++ )
	{
		if( i == 0 || Q_stricmp( g_PlayerExtraInfo[players[i]].teamname, g_PlayerExtraInfo[players[i - 1]].teamname ))
			teams++;
	}

	const int line = HudText_LineHeight();
	const int pad = line / 2;
	const int row = line + pad / 2;
	const int column = line * 4;
	const int width = Q_min( line * 26, ScreenWidth - pad * 4 );
	const int rows = Q_min( (int)players.size() + teams, Q_max(( ScreenHeight * 3 / 4 ) / row, 1 ));
	const int height = pad * 3 + row * ( rows + 1 );
	const int x = ( ScreenWidth - width ) / 2;
	const int y = Q_max(( ScreenHeight - height ) / 3, pad );
	const int right = x + width - pad;

	MenuBox( x, y, width, height, 200, false );
	int lineY = y + pad;
	const auto cell = [&]( int columnNumber, int atY, const std::string &text, const hud_color_t &color )
	{
		// columns from the right: ping, deaths, frags
		Text( right - column * columnNumber - HudText_Width( text ), atY, text, color, 1.0f );
	};
	Text( x + pad, lineY, HudNotes_Text( teamplay ? "Teams" : "Player" ), MENU_ORANGE, 1.0f );
	cell( 2, lineY, HudNotes_Text( "frags" ), MENU_ORANGE );
	cell( 1, lineY, HudNotes_Text( "deaths" ), MENU_ORANGE );
	cell( 0, lineY, HudNotes_Text( "ping" ), MENU_ORANGE );
	Rule( x + pad, lineY + row, width - pad * 2, 1, MENU_ORANGE, 255 );
	lineY += row + pad;

	int drawn = 0;
	const char *team = nullptr;
	for( int i : players )
	{
		const extra_player_info_t &extra = g_PlayerExtraInfo[i];
		if( teamplay && ( !team || Q_stricmp( team, extra.teamname )))
		{
			team = extra.teamname;
			if( drawn++ >= rows )
				break;
			Text( x + pad, lineY, team, MENU_LIGHT, 1.0f );
			lineY += row;
		}
		if( drawn++ >= rows )
			break;

		const bool own = g_PlayerInfoList[i].thisplayer != 0;
		if( own )
			Fill( x + pad / 2, lineY - pad / 4, width - pad, row, MENU_ORANGE, 60 );
		const hud_color_t &color = own ? MENU_LIGHT : MENU_WHITE;
		Text( x + pad * ( teamplay ? 2 : 1 ), lineY, g_PlayerInfoList[i].name, color, 1.0f );
		cell( 2, lineY, std::to_string( extra.frags ), color );
		cell( 1, lineY, std::to_string( extra.deaths ), color );
		cell( 0, lineY, std::to_string( g_PlayerInfoList[i].ping ), color );
		lineY += row;
	}
}

/*
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "hud_panel.h"
#include "parsemsg.h"
#include "hud_notes.h"
#include "inspect_hud.h"
#include <utility>
#include <vector>

static std::string g_title;
static std::string g_footer;
static std::vector<std::pair<std::string, std::string>> g_rows;
static float g_left;	// seconds until the box is gone
static float g_age;

static constexpr float SHOWN = 10.0f;
static constexpr float FADE = 0.6f;

// "@name" is a fixed text of the game, everything else comes from the map
static std::string Localize( const std::string &text )
{
	return !text.empty() && text[0] == '@' ? HudNotes_Text( text.substr( 1 )) : text;
}

static int __MsgFunc_Inspect( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	g_title = Localize( READ_STRING( ));
	g_footer = Localize( READ_STRING( ));
	g_rows.clear();
	for( int count = READ_BYTE(); count > 0; count-- )
	{
		std::string label = HudNotes_Text( READ_STRING( ));
		std::string value = Localize( READ_STRING( ));
		g_rows.emplace_back( std::move( label ), std::move( value ));
	}
	END_READ();

	g_left = SHOWN;
	g_age = 0.0f;
	return 1;
}

void InspectHud_Draw( float timeDelta )
{
	if( g_left <= 0.0f )
		return;
	g_left -= timeDelta;
	g_age += timeDelta;

	const float fade = Q_min( Clamp01( g_age / 0.2f ), Clamp01( g_left / FADE ));
	const int lineHeight = HudText_LineHeight();
	const int pad = lineHeight * 2 / 3;

	int labelWidth = 0, valueWidth = 0;
	for( const auto &row : g_rows )
	{
		labelWidth = Q_max( labelWidth, HudText_Width( row.first ));
		valueWidth = Q_max( valueWidth, HudText_Width( row.second ));
	}
	const int width = Q_max( Q_max( labelWidth + valueWidth + pad * 4, HudText_Width( g_title ) + pad * 2 ),
		Q_max( HudText_Width( g_footer ) + pad * 2, ScreenWidth / 5 ));
	const int headerHeight = lineHeight + pad * 2;
	const int footerHeight = g_footer.empty() ? 0 : lineHeight + pad;
	const int height = headerHeight + (int)g_rows.size() * lineHeight + footerHeight + pad * 2;
	// right of the crosshair, which stays free
	const int x = ScreenWidth - width - ScreenWidth / 40;
	const int y = ( ScreenHeight - height ) / 2;

	MenuBox( x, y, width, height, 215.0f * fade, false );
	Fill( x + 2, y + 2, width - 4, headerHeight - 2, MENU_ORANGE, 36.0f * fade );
	Rule( x + 2, y + headerHeight, width - 4, 1, MENU_ORANGE, 220.0f * fade );
	Text( x + pad, y + pad, g_title, MENU_ORANGE, fade );

	int line = y + headerHeight + pad;
	for( const auto &row : g_rows )
	{
		// the numbers a report should name stand out
		const bool number = row.first.size() > 2 && row.first.compare( row.first.size() - 2, 2, "ID" ) == 0;
		if( number )
			Fill( x + 2, line, width - 4, lineHeight, MENU_ORANGE, 40.0f * fade );
		Text( x + pad, line, row.first, MENU_LIGHT, fade * 0.8f );
		Text( x + pad * 3 + labelWidth, line, row.second, number ? MENU_ORANGE : MENU_WHITE, fade );
		line += lineHeight;
	}

	if( !g_footer.empty( ))
	{
		Rule( x + 2, line + pad / 2, width - 4, 1, MENU_ORANGE, 140.0f * fade );
		Text( x + pad, line + pad, g_footer, MENU_LIGHT, fade * 0.8f );
	}
}

void InspectHud_Init( void )
{
	HOOK_MESSAGE( Inspect );
}

void InspectHud_Reset( void )
{
	g_left = 0.0f;
	g_rows.clear();
}

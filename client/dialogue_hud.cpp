/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "hud_panel.h"
#include "parsemsg.h"
#include "dialogue_hud.h"
#include "hud_notes.h"
#include <vector>

static constexpr float APPEAR_TIME = 0.25f;
static constexpr float LINGER_TIME = 0.6f;
static constexpr float LETTERS_PER_SECOND = 45.0f;

static std::string g_name, g_text;
static hud_color_t g_color;
static bool g_radio, g_hasColor;
static float g_time, g_age;

static int __MsgFunc_Dialogue( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	g_radio = READ_BYTE() != 0;
	for( int i = 0; i < 3; i++ )
		g_color.rgb[i] = READ_BYTE();
	g_hasColor = g_color.rgb[0] || g_color.rgb[1] || g_color.rgb[2];
	g_name = READ_STRING();
	g_text = READ_STRING();
	g_time = READ_SHORT() * 0.1f;
	END_READ();

	g_name = HudNotes_Text( g_name );
	g_text = HudNotes_Text( g_text );
	g_age = 0.0f;
	return 1;
}

// the first letters of a UTF-8 text
static std::string Beginning( const std::string &text, int &letters )
{
	size_t end = 0;
	while( end < text.size() && letters > 0 )
	{
		for( end++; end < text.size() && ( text[end] & 0xC0 ) == 0x80; end++ );
		letters--;
	}
	return text.substr( 0, end );
}

void DialogueHud_Draw( float timeDelta )
{
	if( g_text.empty( ))
		return;
	g_age += timeDelta;
	if( g_age >= g_time + LINGER_TIME )
	{
		g_text.clear();
		return;
	}
	if( CVAR_GET_FLOAT( "cl_subtitles" ) == 0.0f )
		return;

	const float fade = Q_min( Clamp01( g_age / APPEAR_TIME ), Clamp01(( g_time + LINGER_TIME - g_age ) / LINGER_TIME ));
	const hud_color_t accent = g_hasColor ? g_color : hud_color_t{{ gHUD.m_color.r, gHUD.m_color.g, gHUD.m_color.b }};
	const hud_color_t background = {{ 8, 12, 18 }};
	const hud_color_t white = {{ 235, 240, 245 }};

	const int lineHeight = HudText_LineHeight();
	const int pad = lineHeight * 2 / 3;
	const int width = Q_min( ScreenWidth * 6 / 10, Q_max( ScreenWidth * 2 / 5, lineHeight * 30 ));
	const std::vector<std::string> lines = HudText_Split( g_text, width - pad * 4 );
	const int height = ( (int)lines.size() + 1 ) * lineHeight + pad * 3;
	const int x = ( ScreenWidth - width ) / 2;
	const int y = ScreenHeight * 4 / 5 - height + (int)(( 1.0f - Clamp01( g_age / APPEAR_TIME )) * lineHeight );

	Panel( x, y, width, height, pad * 2, background, 190.0f * fade );
	Fill( x, y, 3, height, accent, 255 * fade );
	Rule( x + 3, y, width - 3 - pad * 2, 1, accent, 220 * fade );
	Rule( x + 3, y + pad + lineHeight + pad / 2, width - 3, 1, accent, 120 * fade );

	Text( x + pad * 2, y + pad, g_name, accent, fade );
	if( g_radio )
	{
		// signal bars which move while the voice comes through
		const int nameEnd = x + pad * 3 + HudText_Width( g_name );
		for( int i = 0; i < 7; i++ )
		{
			const float wave = g_age < g_time ? fabs( sin( g_age * ( 7.0f + i ) + i * 1.7f )) : 0.15f;
			const int bar = 2 + (int)(( lineHeight - 2 ) * wave );
			Fill( nameEnd + i * 4, y + pad + ( lineHeight - bar ) / 2, 2, bar, accent, 230 * fade );
		}
		const std::string label = HudNotes_Text( "RADIO" );
		Text( x + width - HudText_Width( label ) - pad * 4, y + pad, label, accent, fade * 0.7f );
	}

	int letters = (int)( g_age * LETTERS_PER_SECOND );
	int lineY = y + pad * 2 + lineHeight;
	for( const std::string &line : lines )
	{
		if( letters <= 0 )
			break;
		Text( x + pad * 2, lineY, Beginning( line, letters ), white, fade );
		lineY += lineHeight;
	}
}

void DialogueHud_Init( void )
{
	HOOK_MESSAGE( Dialogue );
}

void DialogueHud_Reset( void )
{
	g_text.clear();
}

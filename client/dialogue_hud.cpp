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

// what a box shows: a line of a dialogue, or a notice of the game
struct box_t
{
	std::string name, text;
	hud_color_t color;
	bool radio, hasColor;
	float time, age;
};

enum { BOX_VOICE, BOX_RADIO, BOX_NOTICE };

// a notice must not cut off a dialogue, so each has its own box
static box_t g_talk, g_notice;

static int __MsgFunc_Dialogue( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	box_t box = {};
	const int kind = READ_BYTE();
	box.radio = kind == BOX_RADIO;
	for( int i = 0; i < 3; i++ )
		box.color.rgb[i] = READ_BYTE();
	box.hasColor = box.color.rgb[0] || box.color.rgb[1] || box.color.rgb[2];
	box.name = READ_STRING();
	box.text = READ_STRING();
	box.time = READ_SHORT() * 0.1f;
	END_READ();

	box.name = HudNotes_Text( box.name );
	box.text = HudNotes_Text( box.text );
	( kind == BOX_NOTICE ? g_notice : g_talk ) = box;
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

static bool Advance( box_t &box, float timeDelta )
{
	if( box.text.empty( ))
		return false;
	box.age += timeDelta;
	if( box.age < box.time + LINGER_TIME )
		return true;
	box.text.clear();
	return false;
}

// draws the box with its lower edge at bottom, returns where its upper edge is
static int Draw( const box_t &box, int bottom )
{
	const float fade = Q_min( Clamp01( box.age / APPEAR_TIME ), Clamp01(( box.time + LINGER_TIME - box.age ) / LINGER_TIME ));
	const hud_color_t accent = box.hasColor ? box.color : hud_color_t{{ gHUD.m_color.r, gHUD.m_color.g, gHUD.m_color.b }};
	const hud_color_t background = {{ 8, 12, 18 }};
	const hud_color_t white = {{ 235, 240, 245 }};

	const int lineHeight = HudText_LineHeight();
	const int pad = lineHeight * 2 / 3;
	const int width = Q_min( ScreenWidth * 6 / 10, Q_max( ScreenWidth * 2 / 5, lineHeight * 30 ));
	const std::vector<std::string> lines = HudText_Split( box.text, width - pad * 4 );
	const int height = ( (int)lines.size() + 1 ) * lineHeight + pad * 3;
	const int x = ( ScreenWidth - width ) / 2;
	const int y = bottom - height + (int)(( 1.0f - Clamp01( box.age / APPEAR_TIME )) * lineHeight );

	Panel( x, y, width, height, pad * 2, background, 190.0f * fade );
	Fill( x, y, 3, height, accent, 255 * fade );
	Rule( x + 3, y, width - 3 - pad * 2, 1, accent, 220 * fade );
	Rule( x + 3, y + pad + lineHeight + pad / 2, width - 3, 1, accent, 120 * fade );

	Text( x + pad * 2, y + pad, box.name, accent, fade );
	if( box.radio )
	{
		// signal bars which move while the voice comes through
		const int nameEnd = x + pad * 3 + HudText_Width( box.name );
		for( int i = 0; i < 7; i++ )
		{
			const float wave = box.age < box.time ? fabs( sin( box.age * ( 7.0f + i ) + i * 1.7f )) : 0.15f;
			const int bar = 2 + (int)(( lineHeight - 2 ) * wave );
			Fill( nameEnd + i * 4, y + pad + ( lineHeight - bar ) / 2, 2, bar, accent, 230 * fade );
		}
		const std::string label = HudNotes_Text( "RADIO" );
		Text( x + width - HudText_Width( label ) - pad * 4, y + pad, label, accent, fade * 0.7f );
	}

	int letters = (int)( box.age * LETTERS_PER_SECOND );
	int lineY = y + pad * 2 + lineHeight;
	for( const std::string &line : lines )
	{
		if( letters <= 0 )
			break;
		Text( x + pad * 2, lineY, Beginning( line, letters ), white, fade );
		lineY += lineHeight;
	}
	return bottom - height;
}

void DialogueHud_Draw( float timeDelta )
{
	const bool talk = Advance( g_talk, timeDelta );
	const bool notice = Advance( g_notice, timeDelta );
	int bottom = ScreenHeight * 4 / 5;

	if( talk && CVAR_GET_FLOAT( "cl_subtitles" ) != 0.0f )
		bottom = Draw( g_talk, bottom ) - HudText_LineHeight() / 2;
	// a notice is no subtitle, it always shows
	if( notice )
		Draw( g_notice, bottom );
}

void DialogueHud_Init( void )
{
	HOOK_MESSAGE( Dialogue );
}

void DialogueHud_Reset( void )
{
	g_talk.text.clear();
	g_notice.text.clear();
}

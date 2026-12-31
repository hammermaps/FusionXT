/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "hud_panel.h"
#include "parsemsg.h"
#include "dialogue_hud.h"
#include "triangleapi.h"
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
	std::string video;	// movie in media/ of who speaks
	float time, age;
};

enum { BOX_VOICE, BOX_RADIO, BOX_NOTICE };

// a notice must not cut off a dialogue, so each has its own box
static box_t g_talk, g_notice;

// the window of who speaks with a picture, top right
static struct
{
	movie_state_s *movie;
	std::string name;
	int width, height;
} g_video;

static cvar_t *cl_commvideo;	// 0: only the voice of the movie, no window

static void CloseVideo( void )
{
	if( g_video.movie )
		FREE_CINEMATIC( g_video.movie );
	g_video.movie = nullptr;
	g_video.name.clear();
}

// the engine stays with the movie from line to line of the same speaker
static bool OpenVideo( const std::string &name )
{
	if( name == g_video.name )
		return g_video.movie != nullptr;
	CloseVideo();
	g_video.name = name;
	g_video.movie = OPEN_CINEMATIC( name.c_str(), true );
	float length;
	if( g_video.movie && ( !CIN_GET_VIDEO_INFO( g_video.movie, &g_video.width, &g_video.height, &length ) || g_video.width <= 0 ))
	{
		FREE_CINEMATIC( g_video.movie );
		g_video.movie = nullptr;
	}
	if( !g_video.movie )
		return false;	// no FFmpeg or no file
	// the sound comes from the player like a voice; the engine drops the number of the world
	const cl_entity_t *player = gEngfuncs.GetLocalPlayer();
	CIN_SET_PARM( g_video.movie, AVI_RENDER_TEXNUM, 0, AVI_ENTNUM, player ? player->index : 1,
		AVI_VOLUME, 255, AVI_ATTN, 0.0, AVI_PARM_LAST );
	return true;
}

// signal bars which move while the voice comes through, returns their width
static int DrawSignal( int x, int y, const box_t &box, const hud_color_t &color, float fade )
{
	const int lineHeight = HudText_LineHeight();
	for( int i = 0; i < 7; i++ )
	{
		const float wave = box.age < box.time ? fabs( sin( box.age * ( 7.0f + i ) + i * 1.7f )) : 0.15f;
		const int bar = 2 + (int)(( lineHeight - 2 ) * wave );
		Fill( x + i * 4, y + ( lineHeight - bar ) / 2, 2, bar, color, 230 * fade );
	}
	return 7 * 4;
}

// interference of a radio link which is just coming up or going
static void DrawStatic( int x, int y, int width, int height, float amount, float time )
{
	const int cell = Q_max( ScreenHeight / 240, 2 );
	uint32_t noise = (uint32_t)( time * 30.0f ) * 2654435761u + 1u;

	for( int row = 0; row < height; row += cell )
	{
		for( int column = 0; column < width; column += cell * 3 )
		{
			noise = noise * 1664525u + 1013904223u;
			const byte grey = noise >> 24;
			if(( noise >> 16 & 255 ) > amount * 255.0f )
				continue;
			Fill( x + column, y + row, Q_min( cell * 3, width - column ), Q_min( cell, height - row ),
				{{ grey, grey, grey }}, 255.0f );
		}
	}
}

static void DrawVideo( const box_t &box )
{
	// the voice stays when the window is not wanted
	if( cl_commvideo && cl_commvideo->value == 0.0f )
	{
		CIN_SET_PARM( g_video.movie, AVI_RENDER_W, 0, AVI_RENDER_H, 0, AVI_PARM_LAST );
		if( !CIN_THINK( g_video.movie ))
			CIN_SET_PARM( g_video.movie, AVI_REWIND, AVI_PARM_LAST );
		return;
	}

	const float fade = Q_min( Clamp01( box.age / APPEAR_TIME ), Clamp01(( box.time + LINGER_TIME - box.age ) / LINGER_TIME ));
	const hud_color_t accent = box.hasColor ? box.color : MENU_ORANGE;
	const int lineHeight = HudText_LineHeight();
	const int pad = Q_max( lineHeight / 3, 4 );
	const int picture = ScreenHeight * 3 / 10;
	const int pictureHeight = picture * g_video.height / g_video.width;
	const int width = picture + pad * 2;
	// the picture opens from its middle line and closes back to it
	const float open = Q_min( Clamp01( box.age / APPEAR_TIME ), Clamp01(( box.time + LINGER_TIME - box.age ) / LINGER_TIME ));
	const int shown = Q_max( (int)( pictureHeight * open ), 2 );
	const int height = shown + lineHeight + pad * 3;
	const int x = ScreenWidth - width - ScreenHeight / 30;
	const int y = ScreenHeight / 30;

	MenuBox( x, y, width, height, 200.0f * fade, false, accent );
	Text( x + pad * 2, y + pad, box.name, accent, fade );
	DrawSignal( x + width - pad * 2 - 7 * 4, y + pad, box, accent, fade );

	// the engine draws the movie in pixels of the window, the HUD may be scaled
	const float scale = CVAR_GET_FLOAT( "width" ) > 0.0f ? CVAR_GET_FLOAT( "width" ) / ScreenWidth : 1.0f;
	CIN_SET_PARM( g_video.movie,
		AVI_RENDER_X, (int)(( x + pad ) * scale ), AVI_RENDER_Y, (int)(( y + lineHeight + pad * 2 ) * scale ),
		AVI_RENDER_W, (int)( picture * scale ), AVI_RENDER_H, (int)( shown * scale ), AVI_PARM_LAST );
	// the picture takes the colour of what was drawn last
	gEngfuncs.pTriAPI->Color4ub( 255, 255, 255, 255 );
	if( !CIN_THINK( g_video.movie ))
		CIN_SET_PARM( g_video.movie, AVI_REWIND, AVI_PARM_LAST );	// a short movie repeats

	if( open < 1.0f )
		DrawStatic( x + pad, y + lineHeight + pad * 2, picture, shown, 1.0f - open, box.age );
}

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
	box.video = READ_STRING();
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
		DrawSignal( x + pad * 3 + HudText_Width( box.name ), y + pad, box, accent, fade );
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

	// also with subtitles off
	if( talk && !g_talk.video.empty() && OpenVideo( g_talk.video ))
		DrawVideo( g_talk );
	else CloseVideo();

	if( talk && CVAR_GET_FLOAT( "cl_subtitles" ) != 0.0f )
		bottom = Draw( g_talk, bottom ) - HudText_LineHeight() / 2;
	// a notice is no subtitle, it always shows
	if( notice )
		Draw( g_notice, bottom );
}

void DialogueHud_Init( void )
{
	HOOK_MESSAGE( Dialogue );
	cl_commvideo = CVAR_REGISTER( "cl_commvideo", "1", FCVAR_ARCHIVE );
}

void DialogueHud_Reset( void )
{
	CloseVideo();
	g_talk.text.clear();
	g_notice.text.clear();
}

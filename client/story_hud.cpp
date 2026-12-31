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
static int g_stamina = -1;	// percent, -1: the server has none
static bool g_tired;
static bool g_hadSuit;	// death takes the suit, the monitor stays

// the heart monitor in the box of the health
static constexpr int ECG_SAMPLES = 150;
static constexpr float ECG_STEP = 0.02f;	// seconds of one sample, the strip shows 3 seconds

static struct
{
	float	values[ECG_SAMPLES];
	float	time, phase, exertion;
	Vector	origin;
} g_ecg;

static int __MsgFunc_Stamina( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	const int value = READ_BYTE();
	END_READ();
	if( value == 0 )
		g_tired = true;
	else if( value >= 30 )
		g_tired = false;
	g_stamina = value > 100 ? -1 : value;
	gEngfuncs.Con_DPrintf( "stamina: %i\n", g_stamina );
	return 1;
}

// one beat, "phase" from 0 to 1: the small wave, the spike and the slow wave after it
static float Beat( float phase )
{
	const auto bump = [phase]( float middle, float width, float height )
	{
		const float x = ( phase - middle ) / width;
		return height * (float)exp( -x * x );
	};
	return bump( 0.12f, 0.035f, 0.18f ) + bump( 0.215f, 0.012f, -0.18f ) + bump( 0.25f, 0.016f, 1.0f )
		+ bump( 0.29f, 0.014f, -0.35f ) + bump( 0.48f, 0.055f, 0.28f );
}

static void UpdateHeart( int health )
{
	const float now = gEngfuncs.GetClientTime();
	if( now < g_ecg.time || now > g_ecg.time + 1.0f )
	{
		g_ecg.time = now - ECG_STEP * ECG_SAMPLES;
		g_ecg.origin = gHUD.m_vecOrigin;
	}

	const float passed = now - g_ecg.time;
	if( passed < ECG_STEP )
		return;
	const int steps = Q_min( (int)( passed / ECG_STEP ), ECG_SAMPLES );

	// how hard the body works: running, and the breath which is missing
	const Vector moved = gHUD.m_vecOrigin - g_ecg.origin;
	const float speed = moved.Length2D() / passed;
	float effort = speed > 2000.0f ? 0.0f : Clamp01(( speed - 80.0f ) / 240.0f );
	if( g_stamina >= 0 )
		effort = Q_max( effort, 1.0f - g_stamina / 100.0f );
	// the heart follows slowly, and calms down more slowly
	const float follow = effort > g_ecg.exertion ? 0.7f : 0.2f;
	g_ecg.exertion += ( effort - g_ecg.exertion ) * Q_min( passed * follow, 1.0f );
	g_ecg.origin = gHUD.m_vecOrigin;

	const float beats = health <= 0 ? 0.0f : ( 62.0f + 70.0f * g_ecg.exertion + 60.0f * ( 1.0f - Clamp01( health / 100.0f ))) / 60.0f;
	memmove( g_ecg.values, g_ecg.values + steps, sizeof( float ) * ( ECG_SAMPLES - steps ));
	for( int i = ECG_SAMPLES - steps; i < ECG_SAMPLES; i++ )
	{
		g_ecg.phase = fmod( g_ecg.phase + beats * ECG_STEP, 1.0f );
		g_ecg.values[i] = health <= 0 ? 0.0f : Beat( g_ecg.phase );
	}
	g_ecg.time = steps == ECG_SAMPLES ? now : g_ecg.time + steps * ECG_STEP;
}

static void DrawHeart( int x, int y, int width, int height, int health )
{
	static const hud_color_t green = {{ 90, 220, 90 }};
	static const hud_color_t yellow = {{ 255, 215, 60 }};
	const hud_color_t &color = health > 50 ? green : health > 25 ? yellow : STORY_RED;

	UpdateHeart( health );
	Fill( x, y, width, height, MENU_BACK, 200 );
	for( int i = 1; i < 12; i++ )
		Fill( x + width * i / 12, y, 1, height, color, 25 );

	const int base = y + height * 2 / 3;
	const float scale = height * 0.6f;
	int last = base - (int)( g_ecg.values[0] * scale );
	for( int i = 1; i < ECG_SAMPLES; i++ )
	{
		const int left = x + width * ( i - 1 ) / ECG_SAMPLES;
		const int right = x + width * i / ECG_SAMPLES;
		const int at = base - (int)( g_ecg.values[i] * scale );
		const float alpha = 50.0f + 205.0f * i / ECG_SAMPLES;
		Fill( left, Q_min( last, at ), Q_max( right - left, 1 ), abs( at - last ) + 2, color, alpha );
		last = at;
	}
}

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
	HOOK_MESSAGE( Stamina );
}

void StoryHud_Reset( void )
{
	g_active = false;
	g_stamina = -1;
	g_tired = false;
	g_hadSuit = false;
	memset( &g_ecg, 0, sizeof( g_ecg ));
}

bool StoryHud_Active( void )
{
	return g_active;
}

bool StoryHud_Vitals( int health )
{
	if( !g_active )
		return false;
	if( gHUD.HasHud( ))
		g_hadSuit = true;
	else if( health > 0 )
		g_hadSuit = false;
	return g_hadSuit;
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
	const int heart = line * 2;
	const int height = row * 2 + pad * 3 + heart;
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
	DrawHeart( x + pad, rowY, width - pad * 2, heart, health );
}

void StoryHud_DrawStamina( void )
{
	if( g_stamina < 0 || gHUD.m_Health.m_iHealth <= 0 || !gHUD.HasHud() || ( gHUD.m_iHideHUDDisplay & ( HIDEHUD_HEALTH | HIDEHUD_ALL )))
		return;

	static const hud_color_t yellow = {{ 255, 215, 60 }};
	const int line = HudText_LineHeight();
	const int width = line * 12;
	const int height = Q_max( line / 3, 5 );
	const int x = ( ScreenWidth - width ) / 2;
	const int y = ScreenHeight - line * 2 - height;
	// quiet while there is nothing to tell
	const float shown = g_stamina >= 100 ? 0.45f : 1.0f;
	const hud_color_t &color = g_tired ? STORY_RED : g_stamina < 35 ? yellow : MENU_LIGHT;

	MenuBox( x - line / 2, y - line - line / 2, width + line, line * 2 + height, 175 * shown, false, g_tired ? STORY_RED : MENU_ORANGE );
	const std::string label = HudNotes_Text( g_tired ? "Exhausted" : "Stamina" );
	Text( x + ( width - HudText_Width( label )) / 2, y - line - line / 8, label, g_tired ? STORY_RED : MENU_WHITE, shown );
	Fill( x, y, width, height, MENU_WHITE, 45 * shown );
	// it shrinks towards the middle
	const int filled = width * g_stamina / 100;
	Fill( x + ( width - filled ) / 2, y, filled, height, color, 255 * shown );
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

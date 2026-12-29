/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "hud_panel.h"
#include "parsemsg.h"
#include "team_hud.h"
#include "hud_notes.h"
#include <vector>

#define TEAM_FLAG_DOWN	1
#define TEAM_FLAG_MEDIC	2
#define TEAM_FLAG_ENGINEER	16
#define TEAM_FLAG_AUTO		32

static constexpr float DOWN_SECONDS = 45.0f;
static constexpr float HIT_TIME = 0.8f;

struct member_t
{
	int		entity = 0;
	std::string	name;
	int		health = 100;
	int		flags = 0;
	int		extra = 0;
	std::vector<int> turrets;	// percent left of each
	float		shown = 100.0f;	// the bar follows the health
	float		hit = 0.0f;	// flashes after damage
};

static std::vector<member_t> g_team;
static cvar_t *cl_teamhud;
static float g_clock;
static bool g_visible, g_choosing;
static int g_chosen;

static int __MsgFunc_TeamStatus( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	g_visible = READ_BYTE() != 0;
	const int count = READ_BYTE();
	std::vector<member_t> team( count );
	for( int i = 0; i < count; i++ )
	{
		member_t &member = team[i];
		member.entity = READ_SHORT();
		member.name = HudNotes_Text( READ_STRING( ));
		member.health = READ_BYTE();
		member.flags = READ_BYTE();
		member.extra = READ_BYTE();
		member.turrets.resize( READ_BYTE( ));
		for( int &left : member.turrets )
			left = READ_BYTE();
		member.shown = (float)member.health;

		if( i < (int)g_team.size() && g_team[i].name == member.name )
		{
			member.shown = g_team[i].shown;
			member.hit = member.health < g_team[i].health ? HIT_TIME : g_team[i].hit;
		}
	}
	END_READ();
	g_team = std::move( team );
	return 1;
}

// lines below the cards for turrets
static int TurretLines( void )
{
	size_t lines = 0;
	for( const member_t &member : g_team )
		lines = Q_max( lines, member.turrets.size( ));
	return (int)lines;
}

int TeamHud_Height( void )
{
	const bool visible = g_visible && cl_teamhud && cl_teamhud->value != 0.0f;
	if( g_team.empty() || ( !visible && !g_choosing ))
		return 0;
	return HudText_LineHeight() * 3 + TurretLines() * ( HudText_LineHeight() * 3 / 2 );
}

void TeamHud_Choose( bool choosing, int entity )
{
	g_choosing = choosing;
	g_chosen = entity;
}

int TeamHud_Count( void )
{
	return (int)g_team.size();
}

int TeamHud_Entity( int member )
{
	return member >= 0 && member < (int)g_team.size() ? g_team[member].entity : 0;
}

int TeamHud_Turrets( int entity )
{
	for( const member_t &member : g_team )
	{
		if( member.entity == entity && ( member.flags & TEAM_FLAG_ENGINEER ))
			return ( member.flags & TEAM_FLAG_AUTO ) ? 2 : 1;
	}
	return 0;
}

bool TeamHud_TurretStands( int entity )
{
	for( const member_t &member : g_team )
	{
		if( member.entity == entity && !member.turrets.empty( ))
			return true;
	}
	return false;
}

const char *TeamHud_Name( int member )
{
	return member >= 0 && member < (int)g_team.size() ? g_team[member].name.c_str() : "";
}

void TeamHud_Draw( float timeDelta )
{
	g_clock = fmod( g_clock + timeDelta, 1000.0f );
	if( !TeamHud_Height( ))
		return;

	// healthy in the colours of the menu, then yellow and red
	const hud_color_t background = MENU_BACK;
	const hud_color_t white = MENU_WHITE;
	const hud_color_t healthy = MENU_ORANGE;
	const hud_color_t hurt = {{ 255, 215, 60 }};
	const hud_color_t red = {{ 255, 60, 45 }};
	const hud_color_t accent = MENU_ORANGE;

	const int lineHeight = HudText_LineHeight();
	const int pad = lineHeight / 3 + 1;
	const int gap = pad + 2;
	const int count = (int)g_team.size();
	const int width = Q_min( lineHeight * 10, ( ScreenWidth * 7 / 10 - gap * ( count - 1 )) / count );
	const int height = lineHeight * 2 + pad * 2;
	int x = ( ScreenWidth - width * count - gap * ( count - 1 )) / 2;
	const int y = pad;

	int number = 0;
	for( member_t &member : g_team )
	{
		number++;
		member.shown += ( member.health - member.shown ) * Q_min( timeDelta * 6.0f, 1.0f );
		member.hit = Q_max( member.hit - timeDelta, 0.0f );

		const bool down = ( member.flags & TEAM_FLAG_DOWN ) != 0;
		const float pulse = 0.5f + 0.5f * sin( g_clock * 6.0f );
		const hud_color_t color = down ? red : member.health > 60 ? healthy : member.health > 30 ? hurt : red;

		const bool chosen = g_choosing && ( g_chosen == 0 || g_chosen == member.entity );
		MenuBox( x, y, width, height, 175, chosen, down ? red : MENU_ORANGE );
		if( down )
			Fill( x + 2, y + 2, width - 4, height - 4, red, 30 + 70 * pulse );
		else if( member.hit > 0.0f )
			Fill( x + 2, y + 2, width - 4, height - 4, red, 130 * member.hit / HIT_TIME );

		int textX = x + pad;
		if( member.flags & TEAM_FLAG_MEDIC )
		{
			// a cross, and a dot for each revive which is left
			const int size = lineHeight * 2 / 3 / 3 * 3;
			const int cy = y + pad + ( lineHeight - size ) / 2;
			Fill( textX + size / 3, cy, size / 3, size, red, 255 );
			Fill( textX, cy + size / 3, size, size / 3, red, 255 );
			textX += size + pad;
			for( int i = 0; !down && i < Q_min( member.extra, 5 ); i++ )
				Fill( x + width - pad - 4 - i * 6, y + height - pad - lineHeight - 1, 4, 4, accent, 230 );
		}
		const std::string name = g_choosing ? std::to_string( number ) + " " + member.name : member.name;
		Text( textX, y + pad, name, chosen ? accent : white, 1.0f );
		static const char *const orders[] = { "", "WAIT", "MOVE", "COVER" };
		const int order = ( member.flags >> 2 ) & 3;
		if( !down && order )
			Text( textX + HudText_Width( name ) + pad, y + pad, HudNotes_Text( orders[order] ), MENU_LIGHT, 0.85f );

		const std::string value = down ? HudNotes_Text( "DOWN" ) + " " + std::to_string( member.extra ) : std::to_string( member.health );
		Text( x + width - pad - HudText_Width( value ), y + pad, value, color, 1.0f );

		const int barX = x + pad, barY = y + pad + lineHeight + lineHeight / 4;
		const int barWidth = width - pad * 2, barHeight = Q_max( lineHeight / 3, 4 );
		const float part = down ? Clamp01( member.extra / DOWN_SECONDS ) : Clamp01( member.shown / 100.0f );
		Fill( barX, barY, barWidth, barHeight, white, 45 );
		Fill( barX, barY, (int)( barWidth * part ), barHeight, color, down ? 150 + 105 * pulse : 255 );
		// parts of the bar
		for( int i = 1; i < 10; i++ )
			Fill( barX + barWidth * i / 10, barY, 1, barHeight, background, 200 );

		// what the engineer has built, under the card
		int lineY = y + height + 3;
		for( int left : member.turrets )
		{
			const int lineSize = lineHeight + 4;
			const std::string label = HudNotes_Text( "Turret" );
			const hud_color_t turretColor = left < 25 ? red : healthy;
			MenuBox( x, lineY, width, lineSize, 160, false, turretColor );
			Text( x + pad, lineY + 2, label, white, 0.85f );
			const int turretX = x + pad * 2 + HudText_Width( label );
			const int turretWidth = x + width - pad - turretX;
			Fill( turretX, lineY + lineSize / 2 - barHeight / 2, turretWidth, barHeight, white, 45 );
			Fill( turretX, lineY + lineSize / 2 - barHeight / 2, turretWidth * left / 100, barHeight, turretColor, 255 );
			lineY += lineSize + 3;
		}
		x += width + gap;
	}
}

void TeamHud_Init( void )
{
	cl_teamhud = CVAR_REGISTER( "cl_teamhud", "1", FCVAR_ARCHIVE );
	HOOK_MESSAGE( TeamStatus );
}

void TeamHud_Reset( void )
{
	g_team.clear();
	g_visible = g_choosing = false;
}

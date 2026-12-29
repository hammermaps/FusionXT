/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "hud.h"
#include "utils.h"
#include "parsemsg.h"
#include "const.h"
#include "render_api/renderer_public.h"
#include "objective_hud.h"
#include "objective_state.h"
#include "hud_config.h"
#include "hud_notes.h"
#include "hud_text.h"
#include <algorithm>
#include <vector>

struct objective_t
{
	std::string	id;
	std::string	text;
	int		state;
	float		time;		// left until a finished one is gone
	bool		hasMarker;
	Vector		marker;
};

static objectives_config_t g_config;
static std::vector<objective_t> g_objectives;

static int __MsgFunc_Objective( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	const int state = READ_BYTE();
	const bool notify = READ_BYTE() != 0;
	const std::string id = READ_STRING();
	const std::string text = READ_STRING();
	const bool hasMarker = READ_BYTE() != 0;
	Vector marker( 0, 0, 0 );
	if( hasMarker )
	{
		marker.x = READ_COORD();
		marker.y = READ_COORD();
		marker.z = READ_COORD();
	}
	END_READ();

	auto entry = std::find_if( g_objectives.begin(), g_objectives.end(), [&]( const objective_t &o ) { return o.id == id; });
	if( state == OBJECTIVE_REMOVED )
	{
		if( entry != g_objectives.end( ))
			g_objectives.erase( entry );
		return 1;
	}
	if( entry == g_objectives.end( ))
		entry = g_objectives.insert( entry, objective_t{ id, id, -1, 0.0f, false, marker });

	// without a text the one it has stays
	if( !text.empty( ))
		entry->text = HudNotes_Text( text );
	const std::string &sound = state == OBJECTIVE_OPEN ? g_config.soundNew : g_config.soundDone;
	if( notify && entry->state != state && !sound.empty( ))
		gEngfuncs.pfnPlaySoundByName( const_cast<char *>( sound.c_str( )), VOL_NORM );
	entry->state = state;
	entry->time = g_config.doneTime;
	entry->hasMarker = hasMarker && state == OBJECTIVE_OPEN;
	entry->marker = marker;
	return 1;
}

static hud_color_t Color( const std::optional<hud_color_t> &color, int r, int g, int b )
{
	return color.value_or( hud_color_t{{ r, g, b }} );
}

// a small diamond where the objective is, at the edge of the screen if out of sight
static void DrawMarker( const Vector &position, const std::string &distance, const hud_color_t &color )
{
	Vector screen( 0, 0, 0 );
	int x, y;
	if( RendererAPI().WorldToScreen( position, screen ) && fabs( screen.x ) <= 0.95f && fabs( screen.y ) <= 0.9f )
	{
		x = (int)(( screen.x + 1.0f ) * 0.5f * ScreenWidth );
		y = (int)(( 1.0f - screen.y ) * 0.5f * ScreenHeight );
	}
	else
	{
		Vector angles, forward, right, up;
		gEngfuncs.GetViewAngles( angles );
		AngleVectors( angles, forward, right, up );
		const Vector way = position - gEngfuncs.GetLocalPlayer()->origin;
		x = DotProduct( way, right ) < 0.0f ? ScreenWidth / 24 : ScreenWidth - ScreenWidth / 24;
		y = ScreenHeight / 2;
	}

	const int size = Q_max( 3, ScreenHeight / 140 );
	for( int row = -size; row <= size; row++ )
	{
		const int half = size - abs( row );
		gEngfuncs.pfnFillRGBABlend( x - half, y + row, half * 2 + 1, 1, color.rgb[0], color.rgb[1], color.rgb[2], 220 );
	}
	if( !distance.empty( ))
		HudText_Draw( x - HudText_Width( distance ) / 2, y + size + 2, distance, color.rgb[0], color.rgb[1], color.rgb[2] );
}

void ObjectiveHud_Draw( float timeDelta )
{
	for( objective_t &objective : g_objectives )
	{
		if( objective.state != OBJECTIVE_OPEN )
			objective.time -= timeDelta;
	}
	g_objectives.erase( std::remove_if( g_objectives.begin(), g_objectives.end(), []( const objective_t &o )
		{ return o.state != OBJECTIVE_OPEN && o.time <= 0.0f; }), g_objectives.end( ));

	const cl_entity_t *player = gEngfuncs.GetLocalPlayer();
	if( g_objectives.empty() || !player )
		return;

	const hud_color_t usual = Color( g_config.color, gHUD.m_color.r, gHUD.m_color.g, gHUD.m_color.b );
	const int left = (int)( ScreenWidth * g_config.x );
	const int lineHeight = HudText_LineHeight() * 5 / 4;
	int y = (int)( ScreenHeight * g_config.y );

	const std::string header = HudNotes_Text( g_config.header );
	HudText_Draw( left, y, header, usual.rgb[0], usual.rgb[1], usual.rgb[2] );
	y += lineHeight;

	for( const objective_t &objective : g_objectives )
	{
		hud_color_t color = usual;
		const char *box = "[  ] ";
		if( objective.state == OBJECTIVE_DONE )
		{
			color = Color( g_config.doneColor, 90, 220, 90 );
			box = "[x] ";
		}
		else if( objective.state == OBJECTIVE_FAILED )
		{
			color = Color( g_config.failedColor, 255, 70, 50 );
			box = "[!] ";
		}

		std::string distance;
		if( objective.hasMarker && g_config.distance )
		{
			const float units = ( objective.marker - player->origin ).Length();
			distance = std::to_string( (int)( units * g_config.metersPerUnit + 0.5f )) + " m";
		}
		std::string line = box + objective.text;
		if( !distance.empty( ))
			line += "  (" + distance + ")";
		HudText_Draw( left, y, line, color.rgb[0], color.rgb[1], color.rgb[2] );
		y += lineHeight;

		if( objective.hasMarker && g_config.marker )
			DrawMarker( objective.marker, distance, color );
	}
}

void ObjectiveHud_Init( void )
{
	HOOK_MESSAGE( Objective );
}

void ObjectiveHud_Reset( void )
{
	g_objectives.clear();
}

void ObjectiveHud_VidInit( void )
{
	config::ErrorList errors;
	std::string text;

	g_config = objectives_config_t();
	if( HudText_ReadFile( "objectives.json", text ))
		g_config.Read( text, "objectives.json", errors );
	for( const std::string &message : errors.Messages( ))
		gEngfuncs.Con_Printf( "^1Error:^7 %s\n", message.c_str( ));
	ObjectiveHud_Reset();
}

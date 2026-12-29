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
	float		age;		// since the last change of the state
	bool		hasMarker;
	Vector		marker;
};

static objectives_config_t g_config;
static std::vector<objective_t> g_objectives;

// a large announcement in the middle of the screen
struct banner_t
{
	std::string	title;
	std::string	text;
	int		state;
	float		age;
};

static std::vector<banner_t> g_banners;
static float g_clock;

static constexpr float SLIDE_IN = 0.35f;
static constexpr float FLASH_TIME = 1.2f;
static constexpr float STRIKE_TIME = 0.5f;
static constexpr float ROW_FADE = 0.6f;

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
		entry = g_objectives.insert( entry, objective_t{ id, id, -1, 0.0f, 100.0f, false, marker });

	// without a text the one it has stays
	if( !text.empty( ))
		entry->text = HudNotes_Text( text );
	const std::string &sound = state == OBJECTIVE_OPEN ? g_config.soundNew : g_config.soundDone;
	if( notify && entry->state != state && !sound.empty( ))
		gEngfuncs.pfnPlaySoundByName( const_cast<char *>( sound.c_str( )), VOL_NORM );
	if( notify && entry->state != state )
	{
		entry->age = 0.0f;
		if( g_config.banner )
		{
			const std::string &title = state == OBJECTIVE_OPEN ? g_config.bannerNew : state == OBJECTIVE_DONE ? g_config.bannerDone : g_config.bannerFailed;
			g_banners.push_back({ HudNotes_Text( title ), entry->text, state, 0.0f });
		}
	}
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

static float Clamp01( float value )
{
	return value < 0.0f ? 0.0f : value > 1.0f ? 1.0f : value;
}

static void Fill( int x, int y, int width, int height, const hud_color_t &color, float alpha )
{
	if( width > 0 && height > 0 && alpha > 0.0f )
		gEngfuncs.pfnFillRGBABlend( x, y, width, height, color.rgb[0], color.rgb[1], color.rgb[2], (int)Q_min( alpha, 255.0f ));
}

static void Text( int x, int y, const std::string &text, const hud_color_t &color, float fade )
{
	int r = color.rgb[0], g = color.rgb[1], b = color.rgb[2];
	ScaleColors( r, g, b, (int)( 255 * Clamp01( fade )));
	HudText_Draw( x, y, text, r, g, b );
}

// solid on the left, fading out to the right, with cut corners on the right side
static void Panel( int x, int y, int width, int height, int cut, const hud_color_t &color, float alpha )
{
	const int STEPS = 24;
	const int solid = width / 2;
	for( int row = 0; row < height; row++ )
	{
		const int edge = Q_max( cut - row, cut - ( height - 1 - row ));
		const int end = width - Q_max( edge, 0 );
		Fill( x, y + row, Q_min( solid, end ), 1, color, alpha );
		for( int step = 0; step < STEPS; step++ )
		{
			const int from = solid + ( width - solid ) * step / STEPS;
			const int to = Q_min( solid + ( width - solid ) * ( step + 1 ) / STEPS, end );
			Fill( x + from, y + row, to - from, 1, color, alpha * ( 1.0f - 0.75f * ( step + 1 ) / STEPS ));
		}
	}
}

// a line which fades to the right
static void Rule( int x, int y, int width, int height, const hud_color_t &color, float alpha )
{
	const int STEPS = 16;
	for( int step = 0; step < STEPS; step++ )
		Fill( x + width * step / STEPS, y, width * ( step + 1 ) / STEPS - width * step / STEPS, height, color, alpha * ( 1.0f - (float)step / STEPS ));
}

static void Line( int x0, int y0, int x1, int y1, int thick, const hud_color_t &color, float alpha )
{
	const int steps = Q_max( abs( x1 - x0 ), abs( y1 - y0 ));
	for( int i = 0; i <= steps; i++ )
		Fill( x0 + ( x1 - x0 ) * i / Q_max( steps, 1 ), y0 + ( y1 - y0 ) * i / Q_max( steps, 1 ), thick, thick, color, alpha );
}

// empty while open, a tick when done, a cross when failed
static void CheckBox( int x, int y, int size, int state, const hud_color_t &color, float fade )
{
	const float alpha = 255.0f * fade;
	const hud_color_t dark = {{ 8, 12, 18 }};
	Fill( x, y, size, 1, color, alpha );
	Fill( x, y + size - 1, size, 1, color, alpha );
	Fill( x, y, 1, size, color, alpha );
	Fill( x + size - 1, y, 1, size, color, alpha );

	if( state == OBJECTIVE_OPEN )
	{
		const float pulse = 0.5f + 0.5f * sin( g_clock * 3.0f );
		Fill( x + size / 3, y + size / 3, size - size / 3 * 2, size - size / 3 * 2, color, alpha * ( 0.35f + 0.65f * pulse ));
		return;
	}
	Fill( x + 2, y + 2, size - 4, size - 4, color, alpha * 0.85f );
	if( state == OBJECTIVE_DONE )
	{
		Line( x + size / 5, y + size / 2, x + size * 2 / 5, y + size * 7 / 10, 2, dark, alpha );
		Line( x + size * 2 / 5, y + size * 7 / 10, x + size * 4 / 5 - 1, y + size / 4, 2, dark, alpha );
	}
	else
	{
		Line( x + size / 4, y + size / 4, x + size * 3 / 4 - 1, y + size * 3 / 4 - 1, 2, dark, alpha );
		Line( x + size * 3 / 4 - 1, y + size / 4, x + size / 4, y + size * 3 / 4 - 1, 2, dark, alpha );
	}
}

static hud_color_t Accent( void )
{
	return Color( g_config.color, gHUD.m_color.r, gHUD.m_color.g, gHUD.m_color.b );
}

static hud_color_t StateColor( int state )
{
	if( state == OBJECTIVE_DONE )
		return Color( g_config.doneColor, 90, 220, 110 );
	if( state == OBJECTIVE_FAILED )
		return Color( g_config.failedColor, 255, 75, 55 );
	return Accent();
}

// a pulsing diamond where the objective is, an arrow at the edge of the screen if out of sight
static void DrawMarker( const Vector &position, const std::string &distance, const hud_color_t &color )
{
	Vector screen( 0, 0, 0 );
	int x, y, side = 0;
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
		side = DotProduct( way, right ) < 0.0f ? -1 : 1;
		x = side < 0 ? ScreenWidth / 30 : ScreenWidth - ScreenWidth / 30;
		y = ScreenHeight / 2;
	}

	const int size = Q_max( 5, ScreenHeight / 90 );
	const hud_color_t dark = {{ 8, 12, 18 }};
	const float wave = fmod( g_clock, 1.6f ) / 1.6f;

	for( int row = -size; row <= size; row++ )
	{
		if( side != 0 )
		{
			// triangle which points to the side
			const int length = size - abs( row );
			const int left = side < 0 ? x - length : x;
			const int shift = (int)( side * 3.0f * sin( g_clock * 5.0f ));
			Fill( left + shift, y + row, length + 1, 1, color, 230 );
			continue;
		}
		const int half = size - abs( row );
		Fill( x - half, y + row, half * 2 + 1, 1, dark, 170 );
		Fill( x - half, y + row, 2, 1, color, 255 );
		Fill( x + half - 1, y + row, 2, 1, color, 255 );
		const int core = size / 2 - abs( row );
		if( core >= 0 )
			Fill( x - core, y + row, core * 2 + 1, 1, color, 255 );
	}

	if( side == 0 )
	{
		// a ring which spreads and fades
		const int ring = size + (int)( size * wave );
		for( int row = -ring; row <= ring; row++ )
		{
			const int half = ring - abs( row );
			Fill( x - half, y + row, 1, 1, color, 200 * ( 1.0f - wave ));
			Fill( x + half, y + row, 1, 1, color, 200 * ( 1.0f - wave ));
		}
	}

	if( !distance.empty( ))
	{
		const int width = HudText_Width( distance ) + 10;
		const int top = y + size + 6;
		const int left = Q_max( 2, Q_min( x - width / 2, ScreenWidth - width - 2 ));
		Fill( left, top, width, HudText_LineHeight() + 4, dark, 180 );
		Fill( left, top, width, 1, color, 200 );
		Text( left + 5, top + 2, distance, color, 1.0f );
	}
}

static void DrawBanner( float timeDelta )
{
	if( g_banners.empty( ))
		return;

	banner_t &banner = g_banners.front();
	banner.age += timeDelta;
	// several in a row go by faster
	const float time = g_banners.size() > 1 ? Q_min( g_config.bannerTime, 2.0f ) : g_config.bannerTime;
	if( banner.age >= time )
	{
		g_banners.erase( g_banners.begin( ));
		return;
	}

	const float open = Clamp01( banner.age / SLIDE_IN );
	const float fade = Q_min( open, Clamp01(( time - banner.age ) / ROW_FADE ));
	const hud_color_t color = StateColor( banner.state );
	const hud_color_t background = Color( g_config.backgroundColor, 8, 12, 18 );
	const hud_color_t white = Color( g_config.textColor, 235, 240, 245 );

	const int lineHeight = HudText_LineHeight();
	const int inner = Q_max( HudText_Width( banner.text ), HudText_Width( banner.title ));
	const int width = (int)( Q_max( inner + ScreenWidth / 8, ScreenWidth / 3 ) * open );
	const int height = lineHeight * 7 / 2;
	const int x = ( ScreenWidth - width ) / 2;
	const int y = (int)( ScreenHeight * 0.13f );

	// fades out to both sides
	const int STEPS = 32;
	for( int step = 0; step < STEPS; step++ )
	{
		const float middle = 1.0f - fabs(( step + 0.5f ) / STEPS * 2.0f - 1.0f );
		const int from = x + width * step / STEPS, to = x + width * ( step + 1 ) / STEPS;
		const float strength = Clamp01( middle * 2.0f ) * fade;
		Fill( from, y, to - from, height, background, g_config.backgroundAlpha * strength );
		Fill( from, y, to - from, 2, color, 255 * strength );
		Fill( from, y + height - 1, to - from, 1, color, 160 * strength );
	}
	if( open < 1.0f )
		return;

	Text(( ScreenWidth - HudText_Width( banner.title )) / 2, y + lineHeight / 2 + 2, banner.title, color, fade );
	Text(( ScreenWidth - HudText_Width( banner.text )) / 2, y + lineHeight * 2, banner.text, white, fade );
}

struct row_t
{
	const objective_t *objective;
	std::vector<std::string> lines;
	std::string	distance;
};

void ObjectiveHud_Draw( float timeDelta )
{
	g_clock = fmod( g_clock + timeDelta, 1600.0f );
	for( objective_t &objective : g_objectives )
	{
		objective.age = Q_min( objective.age + timeDelta, 100.0f );
		if( objective.state != OBJECTIVE_OPEN )
			objective.time -= timeDelta;
	}
	g_objectives.erase( std::remove_if( g_objectives.begin(), g_objectives.end(), []( const objective_t &o )
		{ return o.state != OBJECTIVE_OPEN && o.time <= 0.0f; }), g_objectives.end( ));

	const cl_entity_t *player = gEngfuncs.GetLocalPlayer();
	if( !player )
		return;
	DrawBanner( timeDelta );
	if( g_objectives.empty( ))
		return;

	const hud_color_t accent = Accent();
	const hud_color_t background = Color( g_config.backgroundColor, 8, 12, 18 );
	const hud_color_t white = Color( g_config.textColor, 235, 240, 245 );
	const int lineHeight = HudText_LineHeight();
	const int pad = lineHeight * 2 / 3;
	const int box = Q_max( 9, lineHeight * 4 / 5 ) | 1;
	const int textLeft = 4 + pad + box + pad;
	const int width = (int)( ScreenWidth * g_config.width );
	const std::string header = HudNotes_Text( g_config.header );

	std::vector<row_t> rows;
	const int headerHeight = lineHeight + pad * 2;
	int height = headerHeight + pad;
	int open = 0;
	for( const objective_t &objective : g_objectives )
	{
		row_t row{ &objective, {}, {} };
		if( objective.hasMarker && g_config.distance )
		{
			const float units = ( objective.marker - player->origin ).Length();
			row.distance = std::to_string( (int)( units * g_config.metersPerUnit + 0.5f )) + " m";
		}
		const int reserved = row.distance.empty() ? 0 : HudText_Width( row.distance ) + pad * 2;
		row.lines = HudText_Split( objective.text, width - textLeft - reserved - pad );
		if( row.lines.empty( ))
			row.lines.push_back( objective.text );
		height += (int)row.lines.size() * lineHeight + pad;
		open += objective.state == OBJECTIVE_OPEN;
		rows.push_back( std::move( row ));
	}

	const int left = (int)( ScreenWidth * g_config.x );
	const int top = (int)( ScreenHeight * g_config.y );

	Panel( left, top, width, height, pad * 2, background, (float)g_config.backgroundAlpha );
	Fill( left, top, 3, height, accent, 255 );
	Fill( left + 3, top, width / 2, headerHeight, accent, 40 );
	Rule( left + 3, top, width - 3 - pad * 2, 1, accent, 220 );
	Rule( left + 3, top + headerHeight, width - 3, 1, accent, 220 );

	// three small slashes in front of the header
	for( int i = 0; i < 3; i++ )
		Line( left + pad + i * 5, top + pad + lineHeight * 3 / 4, left + pad + i * 5 + lineHeight / 3, top + pad + lineHeight / 4, 2, accent, 255.0f - i * 70 );
	Text( left + pad + 16 + lineHeight / 2, top + pad, header, accent, 1.0f );
	const std::string count = open > 0 ? std::to_string( open ) : "";
	Text( left + width * 3 / 4 - HudText_Width( count ), top + pad, count, white, 0.8f );

	int y = top + headerHeight + pad;
	for( const row_t &row : rows )
	{
		const objective_t &objective = *row.objective;
		const hud_color_t color = StateColor( objective.state );
		const float fade = objective.state == OBJECTIVE_OPEN ? 1.0f : Clamp01( objective.time / ROW_FADE );
		const int rowHeight = (int)row.lines.size() * lineHeight;
		const int slide = (int)(( 1.0f - Clamp01( objective.age / SLIDE_IN )) * width / 4 );
		const int x = left - slide;

		// lights up when it has just changed
		const float flash = 1.0f - Clamp01( objective.age / FLASH_TIME );
		Rule( left + 3, y - pad / 2, width - 3, rowHeight + pad, color, 110 * flash * fade );

		CheckBox( x + 4 + pad, y + ( lineHeight - box ) / 2, box, objective.state, color, fade );
		const hud_color_t &textColor = objective.state == OBJECTIVE_OPEN ? white : color;
		for( size_t i = 0; i < row.lines.size(); i++ )
		{
			const int lineY = y + (int)i * lineHeight;
			Text( x + textLeft, lineY, row.lines[i], textColor, fade );
			if( objective.state == OBJECTIVE_DONE )
				Fill( x + textLeft, lineY + lineHeight / 2, (int)( HudText_Width( row.lines[i] ) * Clamp01( objective.age / STRIKE_TIME )), 1, color, 220 * fade );
		}
		if( !row.distance.empty( ))
		{
			const int textWidth = HudText_Width( row.distance );
			const int dx = left + width - textWidth - pad * 2;
			Fill( dx - 5, y - 1, textWidth + 10, lineHeight + 2, accent, 45 * fade );
			Fill( dx + textWidth + 4, y - 1, 2, lineHeight + 2, accent, 200 * fade );
			Text( dx, y, row.distance, accent, fade );
		}
		y += rowHeight + pad;
	}

	for( const row_t &row : rows )
	{
		if( row.objective->hasMarker && g_config.marker )
			DrawMarker( row.objective->marker, row.distance, Accent( ));
	}
}

void ObjectiveHud_Init( void )
{
	HOOK_MESSAGE( Objective );
}

void ObjectiveHud_Reset( void )
{
	g_objectives.clear();
	g_banners.clear();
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

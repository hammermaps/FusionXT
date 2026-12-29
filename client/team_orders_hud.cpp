/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "hud_panel.h"
#include <vector>
#include "parsemsg.h"
#include "keydefs.h"
#include "const.h"
#include "com_model.h"
#include "entity_types.h"
#include "event_api.h"
#include "pm_defs.h"
#include "render_api/renderer_public.h"
#include "team_orders_hud.h"
#include "team_order.h"
#include "hud_notes.h"
#include "team_hud.h"

#define WHEEL_RANGE		12.0f	// degrees of view movement from the middle to an entry
#define ORDER_DISTANCE	1500.0f

enum class state_t { Closed, Wheel, Ghost };

static team_orders_config_t g_config;
static state_t g_state = state_t::Closed;
static bool g_enabled;
static Vector g_baseAngles;
static float g_cursorX, g_cursorY;
static int g_chosen = -1;	// entry of the wheel
static int g_order;
static int g_target;		// entity the order is for, 0: all
static bool g_valid;
static Vector g_spot;
static float g_clock;
static cl_entity_t g_ghost[2];	// the figure and the orange shimmer over it

// cl_teamorder_slowmo: slow motion while choosing, only when playing alone
static cvar_t *cl_teamorder_slowmo;
static float g_usualScale;	// 0: not slowed

static void SlowTime( bool slow )
{
	if( slow && !g_usualScale && gEngfuncs.GetMaxClients() == 1
		&& cl_teamorder_slowmo->value > 0.0f && cl_teamorder_slowmo->value < 1.0f )
	{
		g_usualScale = gEngfuncs.pfnGetCvarFloat( "sys_timescale" );
		gEngfuncs.Cvar_SetValue( "sys_timescale", g_usualScale * Q_max( cl_teamorder_slowmo->value, 0.05f ));
	}
	else if( !slow && g_usualScale )
	{
		gEngfuncs.Cvar_SetValue( "sys_timescale", g_usualScale );
		g_usualScale = 0.0f;
	}
}

static void Close( void )
{
	SlowTime( false );
	g_state = state_t::Closed;
	TeamHud_Choose( false, 0 );
}

// place of the chosen one in the team, -1: all
static int Chosen( void )
{
	for( int i = 0; i < TeamHud_Count(); i++ )
	{
		if( g_target && TeamHud_Entity( i ) == g_target )
			return i;
	}
	return -1;
}

// the entries of the wheel: those for turrets only in the menu of an engineer
static std::vector<team_order_entry_t> g_wheel;

static void FillWheel( void )
{
	g_wheel.clear();
	const int turrets = TeamHud_Turrets( g_target );
	for( const team_order_entry_t &entry : g_config.orders )
	{
		if(( entry.order == ORDER_TURRET || entry.order == ORDER_TURRET_AUTO ) && !turrets )
			continue;
		if( entry.order == ORDER_TURRET_REMOVE && !TeamHud_TurretStands( g_target ))
			continue;
		g_wheel.push_back( entry );
	}
}

// the switch says how it stands
static std::string Label( const team_order_entry_t &entry )
{
	std::string label = HudNotes_Text( entry.label );
	if( entry.order == ORDER_TURRET_AUTO )
		label += ": " + HudNotes_Text( TeamHud_Turrets( g_target ) == 2 ? "on" : "off" );
	return label;
}

// 0: the whole team, 1 and up: a member
static void Choose( int number )
{
	if( g_state == state_t::Closed || number < 0 || number > TeamHud_Count( ))
		return;
	g_target = number ? TeamHud_Entity( number - 1 ) : 0;
	if( g_state == state_t::Wheel )
		FillWheel();
	TeamHud_Choose( true, g_target );
}

static void Step( int step )
{
	const int count = TeamHud_Count() + 1;
	Choose(( Chosen() + 1 + step + count ) % count );
}

static void NextMember( void )
{
	Step( 1 );
}

static void Member( void )
{
	if( gEngfuncs.Cmd_Argc() > 1 )
		Choose( atoi( gEngfuncs.Cmd_Argv( 1 )));
}

// what is under the crosshair
static bool Look( pmtrace_t &trace )
{
	cl_entity_t *player = gEngfuncs.GetLocalPlayer();
	if( !player )
		return false;

	Vector angles, forward, right, up, view;
	gEngfuncs.GetViewAngles( angles );
	AngleVectors( angles, forward, right, up );
	gEngfuncs.pEventAPI->EV_LocalPlayerViewheight( view );
	const Vector start = player->origin + view;
	const Vector end = start + forward * ORDER_DISTANCE;

	gEngfuncs.pEventAPI->EV_SetUpPlayerPrediction( 0, 1 );
	gEngfuncs.pEventAPI->EV_PushPMStates();
	gEngfuncs.pEventAPI->EV_SetSolidPlayers( player->index - 1 );
	gEngfuncs.pEventAPI->EV_SetTraceHull( 2 );
	gEngfuncs.pEventAPI->EV_PlayerTrace( const_cast<Vector &>( start ), const_cast<Vector &>( end ), PM_NORMAL, -1, &trace );
	gEngfuncs.pEventAPI->EV_PopPMStates();
	return trace.fraction < 1.0f;
}

static bool CanStand( const Vector &spot )
{
	Vector center = spot + Vector( 0, 0, 37 );
	pmtrace_t trace;
	gEngfuncs.pEventAPI->EV_SetUpPlayerPrediction( 0, 1 );
	gEngfuncs.pEventAPI->EV_PushPMStates();
	gEngfuncs.pEventAPI->EV_SetSolidPlayers( -1 );
	gEngfuncs.pEventAPI->EV_SetTraceHull( 0 );
	gEngfuncs.pEventAPI->EV_PlayerTrace( center, center, PM_WORLD_ONLY, -1, &trace );
	gEngfuncs.pEventAPI->EV_PopPMStates();
	return !trace.startsolid;
}

static void Send( int order, const Vector *spot )
{
	char command[128];
	if( spot )
		Q_snprintf( command, sizeof( command ), "team_order %i %i %.1f %.1f %.1f\n", order, g_target, spot->x, spot->y, spot->z );
	else Q_snprintf( command, sizeof( command ), "team_order %i %i\n", order, g_target );
	gEngfuncs.pfnServerCmd( command );
	if( !g_config.sound.empty( ))
		gEngfuncs.pfnPlaySoundByName( const_cast<char *>( g_config.sound.c_str( )), VOL_NORM );
}

static void Open( void )
{
	if( !g_enabled || g_config.orders.empty( ))
		return;
	g_state = state_t::Wheel;
	SlowTime( true );
	gEngfuncs.GetViewAngles( g_baseAngles );
	g_cursorX = g_cursorY = 0.0f;
	g_chosen = -1;

	pmtrace_t trace;
	g_target = 0;
	if( Look( trace ))
	{
		const int index = gEngfuncs.pEventAPI->EV_IndexFromTrace( &trace );
		const cl_entity_t *entity = index > gEngfuncs.GetMaxClients() ? gEngfuncs.GetEntityByIndex( index ) : nullptr;
		if( entity && entity->model && entity->model->type == mod_studio )
			g_target = index;
	}
	// only a member counts as looked at
	if( Chosen() < 0 )
		g_target = 0;
	FillWheel();
	TeamHud_Choose( true, g_target );
}

static void Release( void )
{
	if( g_state != state_t::Wheel )
		return;
	if( g_chosen < 0 || g_chosen >= (int)g_wheel.size( ))
	{
		Close();
		return;
	}

	g_order = g_wheel[g_chosen].order;
	if( g_order == ORDER_MOVE || g_order == ORDER_COVER || g_order == ORDER_TURRET )
	{
		g_state = state_t::Ghost;
		g_valid = false;
	}
	else
	{
		Send( g_order, nullptr );
		Close();
	}
}

static void Confirm( void )
{
	if( g_state == state_t::Ghost && g_valid )
	{
		Send( g_order, &g_spot );
		Close();
	}
}

bool TeamOrders_Key( int down, int key )
{
	if( !g_enabled )
		return false;
	if( g_state != state_t::Closed )
	{
		// who the order is for
		if( key == K_MWHEELUP || key == K_MWHEELDOWN )
		{
			if( down )
				Step( key == K_MWHEELUP ? -1 : 1 );
			return true;
		}
		if( key >= '0' && key <= '6' )
		{
			if( down )
				Choose( key - '0' );
			return true;
		}
	}
	if( g_state == state_t::Ghost )
	{
		if( key == K_MOUSE1 || key == K_MOUSE3 )
		{
			if( down )
				Confirm();
			return true;
		}
		if( key == K_MOUSE2 || key == K_ESCAPE )
		{
			if( down )
				Close();
			return true;
		}
	}
	if( key != K_MOUSE3 )
		return false;
	if( down )
		Open();
	else Release();
	return true;
}

void TeamOrders_Input( void )
{
	if( g_state != state_t::Wheel )
		return;

	Vector angles;
	gEngfuncs.GetViewAngles( angles );
	float yaw = angles.y - g_baseAngles.y;
	while( yaw > 180.0f ) yaw -= 360.0f;
	while( yaw < -180.0f ) yaw += 360.0f;

	g_cursorX += -yaw / WHEEL_RANGE;
	g_cursorY += ( angles.x - g_baseAngles.x ) / WHEEL_RANGE;
	const float length = sqrt( g_cursorX * g_cursorX + g_cursorY * g_cursorY );
	if( length > 1.0f )
	{
		g_cursorX /= length;
		g_cursorY /= length;
	}
	gEngfuncs.SetViewAngles( g_baseAngles );

	g_chosen = -1;
	if( length > 0.35f )
	{
		// the first entry is at the top, the others follow clockwise
		const int count = (int)g_wheel.size();
		if( !count )
			return;
		float turn = atan2( g_cursorX, -g_cursorY ) / ( 2.0f * (float)M_PI );
		if( turn < 0.0f )
			turn += 1.0f;
		g_chosen = (int)( turn * count + 0.5f ) % count;
	}
}

void TeamOrders_AddEntities( void )
{
	if( g_state != state_t::Ghost )
		return;

	pmtrace_t trace;
	g_valid = false;
	if( !Look( trace ))
		return;
	g_spot = trace.endpos;
	g_valid = trace.plane.normal.z > 0.7f && CanStand( g_spot );

	// it looks like the soldier the order is for, for the team like the first one
	const cl_entity_t *soldier = gEngfuncs.GetEntityByIndex( g_target ? g_target : TeamHud_Entity( 0 ));
	int index = 0;
	model_t *model = nullptr;
	if( g_order == ORDER_TURRET )
	{
		soldier = nullptr;
		model = gEngfuncs.CL_LoadModel( "models/sentry.mdl", &index );
	}
	else if( !g_config.ghostModel.empty( ))
		model = gEngfuncs.CL_LoadModel( g_config.ghostModel.c_str(), &index );
	else if( soldier && soldier->model && soldier->model->type == mod_studio )
	{
		model = soldier->model;
		index = soldier->curstate.modelindex;
	}
	if( !model )
		model = gEngfuncs.CL_LoadModel( "models/hgrunt_opfor.mdl", &index );
	if( !model )
		return;

	Vector angles;
	gEngfuncs.GetViewAngles( angles );

	// the renderer keeps its data by the handle, so the entities stay the same
	static bool created;
	for( int i = 0; i < 2; i++ )
	{
		cl_entity_t &ghost = g_ghost[i];
		if( !created || ghost.model != model )
		{
			ghost = cl_entity_t();
			ghost.modelhandle = 0xFFFF;	// INVALID_HANDLE: the renderer makes its data
		}
		ghost.model = model;
		ghost.curstate.modelindex = index;
		ghost.curstate.iuser4 = GHOST_ENTITY_MARK;
		ghost.curstate.body = soldier ? soldier->curstate.body : 0;
		ghost.curstate.skin = soldier ? soldier->curstate.skin : 0;
		ghost.curstate.rendermode = i ? kRenderTransAdd : kRenderTransTexture;
		ghost.curstate.renderamt = i ? 80 : 120;
		ghost.curstate.rendercolor.r = 255;
		ghost.curstate.rendercolor.g = g_valid ? 150 : 40;
		ghost.curstate.rendercolor.b = g_valid ? 50 : 30;
		ghost.curstate.scale = 1.0f;
		ghost.curstate.framerate = 1.0f;
		ghost.curstate.animtime = gEngfuncs.GetClientTime();
		ghost.origin = ghost.curstate.origin = ghost.prevstate.origin = g_spot;
		ghost.angles = ghost.curstate.angles = ghost.prevstate.angles = Vector( 0, angles.y, 0 );
		ghost.latched.prevorigin = g_spot;
		if( gEngfuncs.CL_CreateVisibleEntity( ET_NORMAL, &ghost ))
			ghost.curstate.effects |= EF_FULLBRIGHT;	// cleared while adding
	}
	created = true;
}

// a flat ring on the ground
static void DrawRing( const Vector &spot, const hud_color_t &color )
{
	const float radius = 22.0f + 4.0f * sin( g_clock * 5.0f );
	for( int i = 0; i < 40; i++ )
	{
		const float angle = i * 2.0f * (float)M_PI / 40.0f;
		Vector screen;
		if( RendererAPI().WorldToScreen( spot + Vector( cos( angle ) * radius, sin( angle ) * radius, 1.0f ), screen )
			&& fabs( screen.x ) <= 1.0f && fabs( screen.y ) <= 1.0f )
			Fill( (int)(( screen.x + 1.0f ) * 0.5f * ScreenWidth ) - 1, (int)(( 1.0f - screen.y ) * 0.5f * ScreenHeight ) - 1, 3, 3, color, 255 );
	}
}

void TeamOrders_Draw( float timeDelta )
{
	g_clock = fmod( g_clock + timeDelta, 1000.0f );
	if( g_state == state_t::Closed )
		return;

	const hud_color_t accent = MENU_ORANGE;
	const hud_color_t white = MENU_WHITE;
	const int lineHeight = HudText_LineHeight();
	const int cx = ScreenWidth / 2, cy = ScreenHeight / 2;

	if( g_state == state_t::Ghost )
	{
		const hud_color_t color = g_valid ? MENU_ORANGE : hud_color_t{{ 255, 60, 45 }};
		DrawRing( g_spot, color );
		std::string text = "Not possible here";
		if( g_valid )
		{
			for( const team_order_entry_t &entry : g_config.orders )
			{
				if( entry.order == g_order )
					text = entry.label;
			}
		}
		text = HudNotes_Text( text );
		const int member = Chosen();
		text += "  -  " + ( member < 0 ? HudNotes_Text( "Whole team" ) : std::string( TeamHud_Name( member )));
		const std::string keys = HudNotes_Text( "Left: confirm   Right: cancel" );
		const int width = Q_max( HudText_Width( text ), HudText_Width( keys )) + lineHeight * 2;
		const int y = cy + ScreenHeight / 6;
		MenuBox( cx - width / 2, y, width, lineHeight * 5 / 2, 175, false, color );
		Text( cx - HudText_Width( text ) / 2, y + lineHeight / 4 + 2, text, color, 1.0f );
		Text( cx - HudText_Width( keys ) / 2, y + lineHeight * 5 / 4 + 2, keys, white, 0.7f );
		return;
	}

	const int count = (int)g_wheel.size();
	const int radius = ScreenHeight / 5;
	const int boxHeight = lineHeight * 9 / 4;
	int boxWidth = lineHeight * 8;
	for( const team_order_entry_t &entry : g_wheel )
		boxWidth = Q_max( boxWidth, HudText_Width( Label( entry )) + lineHeight * 2 );

	for( int i = 0; i < count; i++ )
	{
		const float angle = i * 2.0f * (float)M_PI / count;
		const int x = cx + (int)( sin( angle ) * radius * 1.4f ) - boxWidth / 2;
		const int y = cy - (int)( cos( angle ) * radius ) - boxHeight / 2;
		const bool chosen = i == g_chosen;
		const std::string label = Label( g_wheel[i] );

		MenuBox( x, y, boxWidth, boxHeight, chosen ? 215 : 170, chosen );
		Text( x + ( boxWidth - HudText_Width( label )) / 2, y + ( boxHeight - lineHeight ) / 2, label, chosen ? accent : white, 1.0f );
	}

	const int member = Chosen();
	const std::string whom = member < 0 ? HudNotes_Text( "Whole team" ) : std::to_string( member + 1 ) + " " + TeamHud_Name( member );
	const std::string how = HudNotes_Text( "Mouse wheel or 0-6: who" );
	Text( cx - HudText_Width( how ) / 2, cy + lineHeight, how, MENU_LIGHT, 0.9f );
	MenuBox( cx - HudText_Width( whom ) / 2 - 12, cy - lineHeight / 2 - 5, HudText_Width( whom ) + 24, lineHeight + 10, 175, false );
	Text( cx - HudText_Width( whom ) / 2, cy - lineHeight / 2, whom, white, 1.0f );
	// where the mouse points
	const int px = cx + (int)( g_cursorX * radius * 0.6f ), py = cy + (int)( g_cursorY * radius * 0.6f );
	Fill( px - 3, py - 3, 7, 7, accent, 255 );
}

static int __MsgFunc_TeamOrders( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	g_enabled = READ_BYTE() != 0;
	END_READ();
	if( !g_enabled )
		Close();
	return 1;
}

void TeamOrders_Init( void )
{
	cl_teamorder_slowmo = CVAR_REGISTER( "cl_teamorder_slowmo", "0", FCVAR_ARCHIVE );
	HOOK_MESSAGE( TeamOrders );
	// for other keys than the middle mouse button
	gEngfuncs.pfnAddCommand( "+teamorder", Open );
	gEngfuncs.pfnAddCommand( "-teamorder", Release );
	gEngfuncs.pfnAddCommand( "teamorder_confirm", Confirm );
	gEngfuncs.pfnAddCommand( "teamorder_cancel", Close );
	gEngfuncs.pfnAddCommand( "teamorder_next", NextMember );
	gEngfuncs.pfnAddCommand( "teamorder_member", Member );	// <number>, 0: all
}

void TeamOrders_VidInit( void )
{
	config::ErrorList errors;
	std::string text;

	g_config = team_orders_config_t();
	if( HudText_ReadFile( "team_orders.json", text ))
		g_config.Read( text, "team_orders.json", errors );
	for( const std::string &message : errors.Messages( ))
		gEngfuncs.Con_Printf( "^1Error:^7 %s\n", message.c_str( ));
	Close();
}

void TeamOrders_Reset( void )
{
	g_enabled = false;
	Close();
}

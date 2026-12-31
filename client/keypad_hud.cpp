/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "hud_panel.h"
#include "parsemsg.h"
#include "keypad_hud.h"
#include "hud_notes.h"
#include "keydefs.h"

enum { KEYPAD_OPEN = 0, KEYPAD_RIGHT, KEYPAD_WRONG };

static constexpr float RESULT_TIME = 0.8f;
static constexpr float LEAVE_DISTANCE = 64.0f;
static constexpr float CURSOR_RANGE = 12.0f;	// degrees of the mouse from the middle to the edge
// rows from the top; C clears, X closes
static const char BUTTONS[] = "123456789C0X";

static struct
{
	bool		open;
	int		entity, digits, result;
	std::string	title, code, hint;	// hint: the code which was found
	float		resultUntil, cursorX, cursorY;	// resultUntil 0: typing
	Vector		angles, origin;
} g_pad;

static cvar_t *cl_keypad_hint;

static void Close( void )
{
	g_pad.open = false;
}

// every frame, also with the HUD switched off
static void Update( void )
{
	if( !g_pad.open )
		return;
	if( gHUD.m_Health.m_iHealth <= 0 || ( gHUD.m_vecOrigin - g_pad.origin ).Length() > LEAVE_DISTANCE )
		Close();
	else if( g_pad.resultUntil && gEngfuncs.GetClientTime() >= g_pad.resultUntil )
	{
		if( g_pad.result == KEYPAD_RIGHT )
			Close();
		g_pad.code.clear();
		g_pad.resultUntil = 0.0f;
	}
}

static void Press( char button )
{
	Update();
	if( !g_pad.open || g_pad.resultUntil )
		return;

	if( button == 'X' )
		Close();
	else if( button == 'C' )
		g_pad.code.clear();
	else if( button == '<' )
	{
		if( !g_pad.code.empty( ))
			g_pad.code.pop_back();
	}
	else if( button >= '0' && button <= '9' && (int)g_pad.code.size() < g_pad.digits )
	{
		g_pad.code += button;
		gEngfuncs.pfnPlaySoundByName( "buttons/blip1.wav", 0.6f );
		if( (int)g_pad.code.size() == g_pad.digits )
		{
			char command[32];
			Q_snprintf( command, sizeof( command ), "keypad %i %s\n", g_pad.entity, g_pad.code.c_str( ));
			gEngfuncs.pfnServerCmd( command );
		}
	}
}

static int __MsgFunc_Keypad( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	const int what = READ_BYTE();
	const int entity = READ_SHORT();
	const int digits = READ_BYTE();
	const std::string title = READ_STRING();
	const std::string hint = READ_STRING();
	END_READ();
	gEngfuncs.Con_DPrintf( "keypad: %s%s\n", what == KEYPAD_OPEN ? "open" : what == KEYPAD_RIGHT ? "right" : "wrong",
		what == KEYPAD_OPEN && !hint.empty() ? ", code found" : "" );

	if( what == KEYPAD_OPEN )
	{
		g_pad.open = true;
		g_pad.entity = entity;
		g_pad.digits = digits;
		g_pad.title = title.empty() ? "" : HudNotes_Text( title );
		g_pad.code.clear();
		g_pad.hint = hint;
		g_pad.resultUntil = 0.0f;
		g_pad.cursorX = g_pad.cursorY = 0.0f;
		gEngfuncs.GetViewAngles( g_pad.angles );
		g_pad.origin = gHUD.m_vecOrigin;
	}
	else if( g_pad.open && entity == g_pad.entity )
	{
		g_pad.result = what;
		g_pad.resultUntil = gEngfuncs.GetClientTime() + RESULT_TIME;
	}
	return 1;
}

// "keypad_press 5", "keypad_press c": for bindings and tests
static void PressCommand( void )
{
	if( gEngfuncs.Cmd_Argc() > 1 )
		Press( (char)toupper( (unsigned char)gEngfuncs.Cmd_Argv( 1 )[0] ));
}

// the size of the panel, shared by drawing and the cursor
struct layout_t
{
	int x, y, width, height, line, pad, cellX, cellY, cellWidth, cellHeight;
};

static layout_t Layout( void )
{
	layout_t l;
	l.line = HudText_LineHeight();
	l.pad = l.line / 2;
	l.cellWidth = l.line * 3;
	l.cellHeight = l.line * 2;
	l.width = l.cellWidth * 3 + l.pad * 4;
	l.height = l.pad * 8 + l.line * 3 + l.cellHeight * 4;
	l.x = ( ScreenWidth - l.width ) / 2;
	l.y = ( ScreenHeight - l.height ) / 2;
	l.cellX = l.x + l.pad;
	l.cellY = l.y + l.pad * 4 + l.line * 3;
	return l;
}

static void CursorPosition( const layout_t &l, int &x, int &y )
{
	x = l.x + l.width / 2 + (int)( g_pad.cursorX * l.width / 2 );
	y = l.y + l.height / 2 + (int)( g_pad.cursorY * l.height / 2 );
}

static int ButtonAt( const layout_t &l, int x, int y )
{
	for( int i = 0; i < 12; i++ )
	{
		const int left = l.cellX + ( i % 3 ) * ( l.cellWidth + l.pad );
		const int top = l.cellY + ( i / 3 ) * ( l.cellHeight + l.pad );
		if( x >= left && x < left + l.cellWidth && y >= top && y < top + l.cellHeight )
			return i;
	}
	return -1;
}

void KeypadHud_Draw( float timeDelta )
{
	if( !g_pad.open )
		return;

	static const hud_color_t green = {{ 90, 220, 90 }};
	static const hud_color_t red = {{ 255, 60, 45 }};
	const layout_t l = Layout();
	const bool shown = g_pad.resultUntil != 0.0f;
	const hud_color_t &frame = !shown ? MENU_ORANGE : g_pad.result == KEYPAD_RIGHT ? green : red;
	MenuBox( l.x, l.y, l.width, l.height, 220, shown, frame );

	const std::string title = g_pad.title.empty() ? HudNotes_Text( "Code" ) : g_pad.title;
	Text( l.x + ( l.width - HudText_Width( title )) / 2, l.y + l.pad, title, MENU_LIGHT, 1.0f );

	// the display
	const int displayY = l.y + l.pad * 2 + l.line;
	MenuBox( l.x + l.pad, displayY, l.width - l.pad * 2, l.line * 2, 255, false, frame );
	std::string display;
	if( shown )
		display = HudNotes_Text( g_pad.result == KEYPAD_RIGHT ? "OPEN" : "WRONG" );
	else
	{
		for( int i = 0; i < g_pad.digits; i++ )
		{
			display += i < (int)g_pad.code.size() ? g_pad.code[i] : '_';
			display += ' ';
		}
		display.pop_back();
	}
	Text( l.x + ( l.width - HudText_Width( display )) / 2, displayY + l.line / 2, display, shown ? frame : MENU_WHITE, 1.0f );

	int cursorX, cursorY;
	CursorPosition( l, cursorX, cursorY );
	const int under = ButtonAt( l, cursorX, cursorY );
	for( int i = 0; i < 12; i++ )
	{
		const int left = l.cellX + ( i % 3 ) * ( l.cellWidth + l.pad );
		const int top = l.cellY + ( i / 3 ) * ( l.cellHeight + l.pad );
		MenuBox( left, top, l.cellWidth, l.cellHeight, 200, i == under );
		const std::string label( 1, BUTTONS[i] );
		Text( left + ( l.cellWidth - HudText_Width( label )) / 2, top + ( l.cellHeight - l.line ) / 2, label, i == under ? MENU_ORANGE : MENU_WHITE, 1.0f );
	}

	if( !g_pad.hint.empty() && cl_keypad_hint->value != 0.0f )
	{
		const std::string hint = HudNotes_Text( "Found" ) + ": " + g_pad.hint;
		const int width = HudText_Width( hint ) + l.pad * 4;
		const int top = l.y + l.height + l.pad;
		MenuBox( l.x + ( l.width - width ) / 2, top, width, l.line + l.pad, 200, false );
		Text( l.x + ( l.width - HudText_Width( hint )) / 2, top + l.pad / 2, hint, MENU_LIGHT, 1.0f );
	}

	// an arrow of bars
	for( int i = 0; i < l.line; i++ )
		Fill( cursorX, cursorY + i, Q_max( 2, i < l.line * 2 / 3 ? i * 2 / 3 : l.line - i ), 1, MENU_WHITE, 255 );
}

void KeypadHud_Input( void )
{
	Update();
	if( !g_pad.open )
		return;

	Vector angles;
	gEngfuncs.GetViewAngles( angles );
	float yaw = angles.y - g_pad.angles.y;
	while( yaw > 180.0f ) yaw -= 360.0f;
	while( yaw < -180.0f ) yaw += 360.0f;

	g_pad.cursorX = bound( -1.0f, g_pad.cursorX - yaw / CURSOR_RANGE, 1.0f );
	g_pad.cursorY = bound( -1.0f, g_pad.cursorY + ( angles.x - g_pad.angles.x ) / CURSOR_RANGE, 1.0f );
	gEngfuncs.SetViewAngles( g_pad.angles );
}

bool KeypadHud_Key( int down, int key, const char *binding )
{
	if( !g_pad.open )
		return false;

	static const struct { int key; char button; } keys[] =
	{
		{ K_KP_INS, '0' }, { K_KP_END, '1' }, { K_KP_DOWNARROW, '2' }, { K_KP_PGDN, '3' }, { K_KP_LEFTARROW, '4' },
		{ K_KP_5, '5' }, { K_KP_RIGHTARROW, '6' }, { K_KP_HOME, '7' }, { K_KP_UPARROW, '8' }, { K_KP_PGUP, '9' },
		{ K_BACKSPACE, '<' }, { K_ESCAPE, 'X' }, { K_MOUSE2, 'X' },
	};
	char button = key >= '0' && key <= '9' ? (char)key : 0;
	for( const auto &entry : keys )
	{
		if( entry.key == key )
			button = entry.button;
	}
	if( key == K_MOUSE1 )
	{
		const layout_t l = Layout();
		int x, y;
		CursorPosition( l, x, y );
		const int under = ButtonAt( l, x, y );
		if( down && under >= 0 )
			Press( BUTTONS[under] );
		return down != 0;
	}
	if( binding && !Q_stricmp( binding, "+use" ))
		button = 'X';
	if( !button )
		return false;
	// only the presses: a key which was held before must still be released
	if( down )
		Press( button );
	return down != 0;
}

void KeypadHud_Init( void )
{
	HOOK_MESSAGE( Keypad );
	cl_keypad_hint = CVAR_REGISTER( "cl_keypad_hint", "1", FCVAR_ARCHIVE );
	gEngfuncs.pfnAddCommand( "keypad_press", PressCommand );
}

void KeypadHud_Reset( void )
{
	g_pad.open = false;
}

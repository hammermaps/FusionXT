/*
hud_notice.cpp - messages of the game in the box of the radio calls
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "user_messages.h"
#include "hud_notice.h"

void UTIL_HudNotice( CBasePlayer *pPlayer, notice_t kind, const char *title, const char *text )
{
	// black is the colour of the HUD
	static const byte colors[3][3] = {{ 0, 0, 0 }, { 255, 176, 40 }, { 255, 72, 48 }};
	const byte *color = colors[static_cast<int>( kind )];

	MESSAGE_BEGIN( MSG_ONE, gmsgDialogue, NULL, pPlayer->edict() );
		WRITE_BYTE( 2 );	// a notice, not a voice
		for( int i = 0; i < 3; i++ )
			WRITE_BYTE( color[i] );
		WRITE_STRING( title );
		WRITE_STRING( text );
		WRITE_SHORT( 45 );	// tenths of a second
		WRITE_STRING( "" );	// no movie
	MESSAGE_END();
}

/***
*
*	Copyright (c) 1999, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
//
// MOTD.cpp
//
// for displaying a server-sent message of the day
//

#include "hud.h"
#include "utils.h"
#include "parsemsg.h"
#include "hud_notes.h"

DECLARE_MESSAGE( m_MOTD, MOTD );

int CHudMOTD :: Init( void )
{
	gHUD.AddHudElem( this );

	HOOK_MESSAGE( MOTD );

	m_iFlags &= ~HUD_ACTIVE;  // the text is shown by the message boxes
	m_szMOTD[0] = 0;

	return 1;
}

void CHudMOTD :: Reset( void )
{
	m_szMOTD[0] = 0;
}

// the server sends the file in parts
int CHudMOTD :: MsgFunc_MOTD( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );

	int is_finished = READ_BYTE();
	Q_strncat( m_szMOTD, READ_STRING( ), sizeof( m_szMOTD ));

	if( is_finished )
	{
		HudNotes_ShowMotd( m_szMOTD );
		m_szMOTD[0] = 0;
	}

	END_READ();

	return 1;
}

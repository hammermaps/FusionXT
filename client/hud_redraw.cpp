/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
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

#include "story_hud.h"
#include "note_hud.h"
#include "keypad_hud.h"
#include "coop_hud.h"
#include "hud.h"
#include "entity_debug.h"
#include "captions.h"
#include "hud_notes.h"
#include "monster_info.h"
#include "utils.h"
#include "objective_hud.h"
#include "dialogue_hud.h"
#include "inspect_hud.h"
#include "team_hud.h"
#include "team_orders_hud.h"
#include "wound_hud.h"
#include "hud_panel.h"
#include "render_api/renderer_public.h"
#include "turret_bars.h"

#define MAX_LOGO_FRAMES 56

int grgLogoFrame[MAX_LOGO_FRAMES] = 
{
	1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 13, 13, 13, 13, 13, 12, 11, 10, 9, 8, 14, 15,
	16, 17, 18, 19, 20, 20, 20, 20, 20, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 
	29, 29, 29, 29, 29, 28, 27, 26, 25, 24, 30, 31 
};

void CHud::Think( void )
{
	HUDLIST *pList = m_pHudList;

	while( pList )
	{
		if( pList->p->m_iFlags & HUD_ACTIVE )
			pList->p->Think();
		pList = pList->pNext;
	}

	if (m_iFOV == 0 || !m_zoomMode)
	{
		// let players only adjust up in fov, and only if they are not overriden by zoom
		m_iFOV = Q_max(default_fov->value, 90);
	}

	m_color.r = static_cast<uint8_t>(m_pCvarColorRed->value);
	m_color.g = static_cast<uint8_t>(m_pCvarColorGreen->value);
	m_color.b = static_cast<uint8_t>(m_pCvarColorBlue->value);

	// the template of the player
	if( !HasWeapon( WEAPON_SUIT ) && FBitSet( m_iTemplateHud, 2 ))
		m_color = m_templateColor[1];
	else if( FBitSet( m_iTemplateHud, 1 ))
		m_color = m_templateColor[0];
}

// the shader variants which are built at start, in the look of the main menu
static void DrawShaderPrecache( void )
{
	int done = 0, total = 0;
	if( !RendererAPI().IsInitialized() || !RendererAPI().ShaderPrecacheProgress( &done, &total ))
		return;

	const int line = HudText_LineHeight();
	const int width = Q_min( gHUD.m_scrinfo.iWidth * 2 / 5, line * 30 ), height = line * 4;
	const int x = ( gHUD.m_scrinfo.iWidth - width ) / 2, y = gHUD.m_scrinfo.iHeight * 2 / 3;
	const int pad = line, barY = y + line * 2 + line / 4, barHeight = Q_max( line / 2, 6 );

	MenuBox( x, y, width, height, 235.0f, false );
	const std::string count = std::to_string( done ) + " / " + std::to_string( total );
	Text( x + pad, y + line / 2, "Loading shaders", MENU_WHITE, 1.0f );
	Text( x + width - pad - HudText_Width( count ), y + line / 2, count, MENU_LIGHT, 1.0f );
	Fill( x + pad, barY, width - pad * 2, barHeight, MENU_ORANGE, 45.0f );
	Fill( x + pad, barY, ( width - pad * 2 ) * done / Q_max( total, 1 ), barHeight, MENU_ORANGE, 255.0f );
}

int CHud :: Redraw( float flTime, int intermission )
{
	m_fOldTime = m_flTime;	// save time of previous redraw
	m_flTime = flTime;
	m_flTimeDelta = (double)m_flTime - m_fOldTime;

	// Clock was reset, reset delta
	if( m_flTimeDelta < 0 ) m_flTimeDelta = 0;

	m_iIntermission = intermission;
	EntityDebug_DrawNames();	// independent of hud_draw
	EntityDebug_DrawPick();
	DrawShaderPrecache();

	if( m_pCvarDraw->value )
	{
		HUDLIST *pList = m_pHudList;

		while( pList )
		{
			if( !intermission )
			{
				if(( pList->p->m_iFlags & HUD_ACTIVE ) && !( m_iHideHUDDisplay & HIDEHUD_ALL ))
					pList->p->Draw( flTime );
			}
			else
			{
				// it's an intermission, so only draw hud elements that are set
				// to draw during intermissions
				if( pList->p->m_iFlags & HUD_INTERMISSION )
					pList->p->Draw( flTime );
			}
			pList = pList->pNext;
		}
		if( !intermission && !( m_iHideHUDDisplay & HIDEHUD_ALL ))
		{
			MonsterInfo_Draw();
			HudNotes_Draw( m_flTimeDelta );
		}
		if( !intermission && !( m_iHideHUDDisplay & HIDEHUD_ALL ))
		{
			// soldiers without a suit have objectives and hear the radio too
			TurretBars_Draw();	// in the world, under the HUD
			WoundHud_Draw( m_flTimeDelta );	// first, under the texts
			ObjectiveHud_Draw( m_flTimeDelta );
			DialogueHud_Draw( m_flTimeDelta );
			InspectHud_Draw( m_flTimeDelta );
			TeamHud_Draw( m_flTimeDelta );
			CoopHud_Draw( m_flTimeDelta );
			TeamOrders_Draw( m_flTimeDelta );
			StoryHud_DrawStamina();
			KeypadHud_Draw( m_flTimeDelta );
			NoteHud_Draw();
		}
		Captions_Draw( m_flTimeDelta );	// also without the suit or with a hidden HUD
	}

	// are we in demo mode? do we need to draw the logo in the top corner?
	if( m_iLogo )
	{
		int x, y, i;

		if( m_hsprLogo == 0 )
			m_hsprLogo = LoadSprite( "sprites/%d_logo.spr" );

		SPR_Set( m_hsprLogo, 250, 250, 250 );
		
		x = SPR_Width( m_hsprLogo, 0 );
		x = ScreenWidth - x;
		y = SPR_Height(m_hsprLogo, 0) / 2;

		// Draw the logo at 20 fps
		int iFrame = (int)(flTime * 20) % MAX_LOGO_FRAMES;
		i = grgLogoFrame[iFrame] - 1;

		SPR_DrawAdditive( i, x, y, NULL );
	}

 	return 1;
}

int CHud :: DrawHudString( int xpos, int ypos, int iMaxX, char *szString, int r, int g, int b )
{
	// draw the string until we hit the null character or a newline character
	for( byte *szIt = (byte *)szString; *szIt != 0 && *szIt != '\n'; szIt++ )
	{
		int next = xpos + gHUD.m_scrinfo.charWidths[*szIt]; // variable-width fonts look cool
		if( next > iMaxX )
			return xpos;

		TextMessageDrawChar( xpos, ypos, *szIt, r, g, b );
		xpos = next;		
	}
	return xpos;
}

int CHud :: DrawHudNumberString( int xpos, int ypos, int iMinX, int iNumber, int r, int g, int b )
{
	char szString[32];

	Q_snprintf( szString, sizeof( szString ), "%d", iNumber );
	return DrawHudStringReverse( xpos, ypos, iMinX, szString, r, g, b );

}

int CHud :: DrawHudStringReverse( int xpos, int ypos, int iMinX, char *szString, int r, int g, int b )
{
	byte *szIt;
	// find the end of the string
	for( szIt = (byte *)szString; *szIt != 0; szIt++ )
	{
		// we should count the length?		
	}

	// iterate throug the string in reverse
	for( szIt--; szIt != (byte *)(szString - 1); szIt-- )	
	{
		int next = xpos - gHUD.m_scrinfo.charWidths[*szIt]; // variable-width fonts look cool
		if( next < iMinX )
			return xpos;
		xpos = next;

		TextMessageDrawChar( xpos, ypos, *szIt, r, g, b );
	}
	return xpos;
}

int CHud :: DrawHudNumber( int x, int y, int iFlags, int iNumber, int r, int g, int b )
{
	int iWidth = GetSpriteRect( m_HUD_number_0 ).right - GetSpriteRect( m_HUD_number_0 ).left;
	int k;
	
	if( iNumber > 0 )
	{
		// SPR_Draw 100's
		if( iNumber >= 100 )
		{
			k = iNumber/100;
			SPR_Set( GetSprite( m_HUD_number_0 + k ), r, g, b );
			SPR_DrawAdditive( 0, x, y, &GetSpriteRect( m_HUD_number_0 + k ));
			x += iWidth;
		}
		else if( iFlags & ( DHN_3DIGITS ))
		{
			x += iWidth;
		}

		// SPR_Draw 10's
		if( iNumber >= 10 )
		{
			k = (iNumber % 100) / 10;
			SPR_Set( GetSprite( m_HUD_number_0 + k ), r, g, b );
			SPR_DrawAdditive( 0, x, y, &GetSpriteRect( m_HUD_number_0 + k ));
			x += iWidth;
		}
		else if( iFlags & ( DHN_3DIGITS | DHN_2DIGITS ))
		{
			x += iWidth;
		}

		// SPR_Draw ones
		k = iNumber % 10;
		SPR_Set( GetSprite( m_HUD_number_0 + k ), r, g, b );
		SPR_DrawAdditive( 0,  x, y, &GetSpriteRect( m_HUD_number_0 + k ));
		x += iWidth;
	} 
	else if( iFlags & DHN_DRAWZERO ) 
	{
		SPR_Set( GetSprite( m_HUD_number_0 ), r, g, b );

		// SPR_Draw 100's
		if( iFlags & ( DHN_3DIGITS ))
		{
			x += iWidth;
		}

		if( iFlags & ( DHN_3DIGITS|DHN_2DIGITS ))
			x += iWidth;

		SPR_DrawAdditive( 0,  x, y, &GetSpriteRect( m_HUD_number_0 ));
		x += iWidth;
	}
	return x;
}

int CHud :: GetNumWidth( int iNumber, int iFlags )
{
	if( iFlags & ( DHN_3DIGITS ))
		return 3;

	if( iFlags & ( DHN_2DIGITS ))
		return 2;

	if( iNumber <= 0 )
	{
		if( iFlags & ( DHN_DRAWZERO ))
			return 1;
		return 0;
	}

	if( iNumber < 10 )
		return 1;

	if( iNumber < 100 )
		return 2;

	return 3;
}

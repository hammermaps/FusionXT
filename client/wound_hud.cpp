/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "hud_panel.h"
#include "parsemsg.h"
#include "render_api/renderer_public.h"
#include "wound_hud.h"

#define WOUND_FROM		60	// health below which the edges turn red
#define WOUND_BEATS		25	// and below which they pulse
#define HIT_TIME		0.6f

static cvar_t *cl_woundfx;	// strength 0..1
static bool g_enabled;
static int g_health = 100;
static float g_hit;
static float g_clock;

void WoundHud_Draw( float timeDelta )
{
	const int health = gHUD.m_Health.m_iHealth;
	if( health < g_health )
		g_hit = HIT_TIME;
	g_health = health;
	g_hit = Q_max( g_hit - timeDelta, 0.0f );
	g_clock = fmod( g_clock + timeDelta, 1000.0f );

	const float strength = cl_woundfx ? Clamp01( cl_woundfx->value ) : 0.0f;
	float amount = 0.0f;
	if( g_enabled && strength > 0.0f && health > 0 )
	{
		amount = Clamp01(( WOUND_FROM - health ) / (float)( WOUND_FROM - 10 ));
		if( health < WOUND_BEATS )
			amount *= 0.85f + 0.15f * sin( g_clock * 7.0f );
		amount = Q_max( amount, g_hit / HIT_TIME * 0.6f );
	}
	// drawn by the postprocessing, under everything of the HUD
	RendererAPI().SetWounds( amount, strength );
}

static int __MsgFunc_Wounds( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	g_enabled = READ_BYTE() != 0;
	END_READ();
	return 1;
}

// a blow which throws the player
static int __MsgFunc_Blow( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	const float strength = READ_BYTE() / 255.0f;
	END_READ();
	RendererAPI().BlowFelt( strength );
	return 1;
}

void WoundHud_Init( void )
{
	cl_woundfx = CVAR_REGISTER( "cl_woundfx", "1", FCVAR_ARCHIVE );
	HOOK_MESSAGE( Wounds );
	HOOK_MESSAGE( Blow );
}

void WoundHud_Reset( void )
{
	g_enabled = false;
	g_hit = 0.0f;
	g_health = 100;
	RendererAPI().SetWounds( 0.0f, 0.0f );
}

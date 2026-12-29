/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "hud_panel.h"
#include "parsemsg.h"
#include "wound_hud.h"

#define WOUND_FROM		60	// health below which the edges turn red
#define WOUND_BEATS		25	// and below which they pulse
#define HIT_TIME		0.6f
#define STRIPS		32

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
	if( !g_enabled || strength <= 0.0f || health <= 0 )
		return;

	float wound = Clamp01(( WOUND_FROM - health ) / (float)( WOUND_FROM - 10 ));
	if( health < WOUND_BEATS )
		wound *= 0.85f + 0.15f * sin( g_clock * 7.0f );
	const float flash = g_hit / HIT_TIME;
	if( wound <= 0.0f && flash <= 0.0f )
		return;

	const hud_color_t red = {{ 140, 0, 0 }};
	const float amount = Q_max( wound, flash * 0.6f );
	const int depth = (int)( ScreenHeight * ( 0.08f + 0.26f * amount ));

	// every strip lies inside the one before, so the middle stays clear
	for( int i = 0; i < STRIPS; i++ )
	{
		const int from = depth * i / STRIPS, size = depth * ( i + 1 ) / STRIPS - from;
		const float part = 1.0f - (float)i / STRIPS;
		const float alpha = 235.0f * strength * Q_min( amount + 0.25f, 1.0f ) * part * part;
		const int width = ScreenWidth - from * 2, height = ScreenHeight - from * 2 - size * 2;

		Fill( from, from, width, size, red, alpha );
		Fill( from, ScreenHeight - from - size, width, size, red, alpha );
		Fill( from, from + size, size, height, red, alpha );
		Fill( ScreenWidth - from - size, from + size, size, height, red, alpha );
	}
}

static int __MsgFunc_Wounds( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	g_enabled = READ_BYTE() != 0;
	END_READ();
	return 1;
}

void WoundHud_Init( void )
{
	cl_woundfx = CVAR_REGISTER( "cl_woundfx", "1", FCVAR_ARCHIVE );
	HOOK_MESSAGE( Wounds );
}

void WoundHud_Reset( void )
{
	g_enabled = false;
	g_hit = 0.0f;
	g_health = 100;
}

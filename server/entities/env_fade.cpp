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

#include "env_fade.h"
#include "shake.h"

LINK_ENTITY_TO_CLASS( env_fade, CFade );

BEGIN_DATADESC( CFade )
	DEFINE_FIELD( m_flStartTime, FIELD_TIME ),
END_DATADESC()

// pev->dmg_take is duration
// pev->dmg_save is hold duration
#define SF_FADE_IN			0x0001		// Fade in, not out
#define SF_FADE_MODULATE		0x0002		// Modulate, don't blend
#define SF_FADE_ONLYONE		0x0004
#define SF_FADE_PERMANENT		0x0008		// LRC - hold permanently

// the client fades out over the duration and then holds; with SF_FADE_IN it holds first and fades in afterwards
STATE CFade::GetState( void )
{
	if( m_flStartTime == 0.0f )
		return STATE_OFF;

	const float passed = gpGlobals->time - m_flStartTime;

	if( FBitSet( pev->spawnflags, SF_FADE_IN ))
	{
		if( passed < HoldTime( ))
			return STATE_ON;
		return passed < HoldTime() + Duration() ? STATE_TURN_OFF : STATE_OFF;
	}

	if( passed < Duration( ))
		return STATE_TURN_ON;
	return FBitSet( pev->spawnflags, SF_FADE_PERMANENT ) || passed < Duration() + HoldTime() ? STATE_ON : STATE_OFF;
}

void CFade::Spawn( void )
{
	pev->solid	= SOLID_NOT;
	pev->movetype	= MOVETYPE_NONE;
	pev->frame	= 0;
}

void CFade::KeyValue( KeyValueData *pkvd )
{
	if (FStrEq(pkvd->szKeyName, "duration"))
	{
		SetDuration( atof( KeyNumber( pkvd )) );
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "holdtime"))
	{
		SetHoldTime( atof( KeyNumber( pkvd )) );
		pkvd->fHandled = TRUE;
	}
	else
		CPointEntity::KeyValue( pkvd );
}

void CFade::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	int fadeFlags = 0;
	
	if ( !(pev->spawnflags & SF_FADE_IN) )
		fadeFlags |= FFADE_OUT;

	if ( pev->spawnflags & SF_FADE_MODULATE )
		fadeFlags |= FFADE_MODULATE;

	if ( pev->spawnflags & SF_FADE_PERMANENT )	//LRC
		fadeFlags |= FFADE_STAYOUT;				//LRC

	if ( pev->spawnflags & SF_FADE_ONLYONE )
	{
		if ( pActivator->IsNetClient() )
		{
			UTIL_ScreenFade( pActivator, pev->rendercolor, Duration(), HoldTime(), pev->renderamt, fadeFlags );
			m_flStartTime = gpGlobals->time;
		}
	}
	else
	{
		UTIL_ScreenFadeAll( pev->rendercolor, Duration(), HoldTime(), pev->renderamt, fadeFlags );
		m_flStartTime = gpGlobals->time;
	}
	SUB_UseTargets( this, USE_TOGGLE, 0 );
}

// Copyright (C) 2026 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// trigger_enddecay: the end of a mission of Half-Life: Decay. It holds the players, fades to black, shows its
// message and then goes on: to "nextmap" or the end of the game if the mission succeeded, else the map starts
// again. The grades of Decay belong to its mission menu and are not given.

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "triggers.h"
#include "gamerules.h"
#include "shake.h"
#include "key_reader.h"

enum
{
	SF_ENDDECAY_USEONLY = 1,
	SF_ENDDECAY_STAY = 2,	// after a success the map does the rest
};

class CTriggerEndDecay : public CBaseTrigger
{
	DECLARE_CLASS( CTriggerEndDecay, CBaseTrigger );
public:
	void Spawn( void ) override
	{
		if( g_pGameRules->IsDeathmatch( ))
		{
			UTIL_Remove( this );
			return;
		}
		InitTrigger();
		SetUse( &CTriggerEndDecay::EndUse );
		if( !FBitSet( pev->spawnflags, SF_ENDDECAY_USEONLY ))
			SetTouch( &CTriggerEndDecay::EndTouch );
	}

	void KeyValue( KeyValueData *pkvd ) override
	{
		if( ReadStringKey( pkvd, "nextmap", m_iszNextMap ) || ReadStringKey( pkvd, "section", pev->message ))
			return;
		if( FStrEq( pkvd->szKeyName, "success" ))
		{
			m_bSuccess = atoi( KeyNumber( pkvd )) != 0;
			pkvd->fHandled = TRUE;
		}
		else if( FStrEq( pkvd->szKeyName, "holdtime" ))
		{
			m_flHoldTime = atof( KeyNumber( pkvd ));
			pkvd->fHandled = TRUE;
		}
		else if( !strncmp( pkvd->szKeyName, "wounds", 6 ) || !strncmp( pkvd->szKeyName, "kills", 5 ) ||
			!strncmp( pkvd->szKeyName, "accuracy", 8 ))
			pkvd->fHandled = TRUE;	// limits of the grades
		else
			BaseClass::KeyValue( pkvd );
	}

	DECLARE_DATADESC();

private:
	void EndTouch( CBaseEntity *pOther )
	{
		if( pOther->IsPlayer( ))
			End();
	}

	void EndUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) { End(); }

	void End( void )
	{
		SetUse( NULL );
		SetTouch( NULL );
		for( int i = 1; i <= gpGlobals->maxClients; i++ )
		{
			CBasePlayer *pPlayer = static_cast<CBasePlayer *>( UTIL_PlayerByIndex( i ));
			if( pPlayer )
				pPlayer->EnableControl( FALSE );
		}
		const float delay = m_flHoldTime > 0.0f ? m_flHoldTime + 3.0f : 7.0f;
		UTIL_ScreenFadeAll( g_vecZero, 3.0f, delay, 255, FFADE_OUT | FFADE_STAYOUT );
		if( !FStringNull( pev->message ))
			UTIL_ShowMessageAll( STRING( pev->message ));
		SetThink( &CTriggerEndDecay::Finish );
		pev->nextthink = gpGlobals->time + delay;
	}

	void Finish( void )
	{
		SetThink( NULL );
		if( !m_bSuccess )
			SERVER_COMMAND( g_pGameRules->IsMultiplayer() ? "restart\n" : "reload\n" );
		else if( FBitSet( pev->spawnflags, SF_ENDDECAY_STAY ))
			return;
		else if( !FStringNull( m_iszNextMap ))
			CHANGE_LEVEL( (char *)STRING( m_iszNextMap ), NULL );
		else
			g_engfuncs.pfnEndSection( "Decay" );
	}

	string_t	m_iszNextMap = iStringNull;
	float	m_flHoldTime = 0.0f;
	bool	m_bSuccess = false;
};

LINK_ENTITY_TO_CLASS( trigger_enddecay, CTriggerEndDecay );

BEGIN_DATADESC( CTriggerEndDecay )
	DEFINE_KEYFIELD( m_iszNextMap, FIELD_STRING, "nextmap" ),
	DEFINE_KEYFIELD( m_flHoldTime, FIELD_FLOAT, "holdtime" ),
	DEFINE_KEYFIELD( m_bSuccess, FIELD_BOOLEAN, "success" ),
	DEFINE_FUNCTION( EndTouch ),
	DEFINE_FUNCTION( EndUse ),
	DEFINE_FUNCTION( Finish ),
END_DATADESC()

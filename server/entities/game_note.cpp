/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "user_messages.h"
#include "func_keypad.h"

// a page of scripts/notes.json: game_note shows it when triggered, func_note is a paper to read with "use"
class CGameNote : public CBaseDelay
{
	DECLARE_CLASS( CGameNote, CBaseDelay );
public:
	void Spawn( void ) { pev->solid = SOLID_NOT; }
	void KeyValue( KeyValueData *pkvd );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	DECLARE_DATADESC();

protected:
	void Show( CBasePlayer *pPlayer );

	string_t	m_iszNote;
	string_t	m_iszKeypad;	// the note tells the code of this keypad
};

LINK_ENTITY_TO_CLASS( game_note, CGameNote );

BEGIN_DATADESC( CGameNote )
	DEFINE_KEYFIELD( m_iszNote, FIELD_STRING, "note" ),
	DEFINE_KEYFIELD( m_iszKeypad, FIELD_STRING, "keypad" ),
END_DATADESC()

void CGameNote::KeyValue( KeyValueData *pkvd )
{
	if( FStrEq( pkvd->szKeyName, "note" ))
	{
		m_iszNote = ALLOC_STRING( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if( FStrEq( pkvd->szKeyName, "keypad" ))
	{
		m_iszKeypad = ALLOC_STRING( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else BaseClass::KeyValue( pkvd );
}

void CGameNote::Show( CBasePlayer *pPlayer )
{
	if( FStringNull( m_iszNote ))
		return;
	if( !FStringNull( m_iszKeypad ))
		Keypad_Reveal( STRING( m_iszKeypad ));
	MESSAGE_BEGIN( MSG_ONE, gmsgNote, NULL, pPlayer->pev );
		WRITE_STRING( STRING( m_iszNote ));
	MESSAGE_END();
}

void CGameNote::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if( pActivator && pActivator->IsPlayer( ))
	{
		Show( static_cast<CBasePlayer *>( pActivator ));
		return;
	}
	// triggered by the map: everybody gets it
	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBaseEntity *player = UTIL_PlayerByIndex( i );
		if( player )
			Show( static_cast<CBasePlayer *>( player ));
	}
}

class CFuncNote : public CGameNote
{
	DECLARE_CLASS( CFuncNote, CGameNote );
public:
	void Spawn( void )
	{
		pev->solid = SOLID_BSP;
		pev->movetype = MOVETYPE_PUSH;
		SET_MODEL( edict(), STRING( pev->model ));
	}
	int ObjectCaps( void ) { return ( BaseClass::ObjectCaps() & ~FCAP_ACROSS_TRANSITION ) | FCAP_IMPULSE_USE; }
	// the targets hear of the player who reads it
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
	{
		BaseClass::Use( pActivator, pCaller, useType, value );
		if( pActivator && pActivator == pCaller && pActivator->IsPlayer( ))
			SUB_UseTargets( pActivator, USE_TOGGLE, 0 );
	}
};

LINK_ENTITY_TO_CLASS( func_note, CFuncNote );

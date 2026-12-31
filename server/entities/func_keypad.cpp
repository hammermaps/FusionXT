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
#include "gamerules.h"
#include "skill.h"
#include <string.h>

#define SF_KEYPAD_STAYS_OPEN	1	// after the right code "use" fires the target without asking again
#define SF_KEYPAD_ONCE		2	// after the right code it does nothing any more

#define KEYPAD_REACH		128.0f
#define KEYPAD_DIGITS		8

enum { KEYPAD_OPEN = 0, KEYPAD_RIGHT, KEYPAD_WRONG };

static const sound_script_default_t SOUND_KEYPAD_OPEN = { "Keypad.Open", CHAN_ITEM, { "buttons/blip1.wav" }};
static const sound_script_default_t SOUND_KEYPAD_RIGHT = { "Keypad.Accept", CHAN_ITEM, { "buttons/button3.wav" }};
static const sound_script_default_t SOUND_KEYPAD_WRONG = { "Keypad.Deny", CHAN_ITEM, { "buttons/button2.wav" }};

// a brush with a keypad: "use" shows it to the player, the right code fires the target
class CFuncKeypad : public CBaseToggle
{
	DECLARE_CLASS( CFuncKeypad, CBaseToggle );
public:
	void Spawn( void );
	void Precache( void );
	void KeyValue( KeyValueData *pkvd );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	int ObjectCaps( void ) { return ( BaseClass::ObjectCaps() & ~FCAP_ACROSS_TRANSITION ) | FCAP_IMPULSE_USE; }
	STATE GetState( void ) { return m_bSolved ? STATE_ON : STATE_OFF; }
	bool IsUsefulFor( CBasePlayer *pPlayer ) override { return !( m_bSolved && FBitSet( pev->spawnflags, SF_KEYPAD_ONCE )); }
	void Enter( CBasePlayer *pPlayer, const char *code );
	void Reveal( void ) { m_bKnown = true; }	// somebody has found the code

	DECLARE_DATADESC();

private:
	int Digits( void ) const;
	bool InReach( CBasePlayer *pPlayer ) const;
	void Tell( CBasePlayer *pPlayer, int what );

	string_t	m_iszCode;
	string_t	m_iszTitle;
	string_t	m_iszFailTarget;
	float	m_flNextTry;
	bool	m_bSolved;
	bool	m_bKnown;	// for the whole team
};

LINK_ENTITY_TO_CLASS( func_keypad, CFuncKeypad );

BEGIN_DATADESC( CFuncKeypad )
	DEFINE_KEYFIELD( m_iszCode, FIELD_STRING, "code" ),
	DEFINE_KEYFIELD( m_iszTitle, FIELD_STRING, "title" ),
	DEFINE_KEYFIELD( m_iszFailTarget, FIELD_STRING, "fail_target" ),
	DEFINE_FIELD( m_flNextTry, FIELD_TIME ),
	DEFINE_FIELD( m_bSolved, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bKnown, FIELD_BOOLEAN ),
END_DATADESC()

void CFuncKeypad::KeyValue( KeyValueData *pkvd )
{
	if( FStrEq( pkvd->szKeyName, "code" ))
	{
		m_iszCode = ALLOC_STRING( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if( FStrEq( pkvd->szKeyName, "title" ))
	{
		m_iszTitle = ALLOC_STRING( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if( FStrEq( pkvd->szKeyName, "fail_target" ))
	{
		m_iszFailTarget = ALLOC_STRING( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else BaseClass::KeyValue( pkvd );
}

int CFuncKeypad::Digits( void ) const
{
	const char *code = FStringNull( m_iszCode ) ? "" : STRING( m_iszCode );
	const size_t length = strlen( code );
	if( length < 1 || length > KEYPAD_DIGITS || strspn( code, "0123456789" ) != length )
		return 0;
	return (int)length;
}

void CFuncKeypad::Precache( void )
{
	PrecacheSoundScript( "Keypad.Open", SOUND_KEYPAD_OPEN );
	PrecacheSoundScript( "Keypad.Accept", SOUND_KEYPAD_RIGHT );
	PrecacheSoundScript( "Keypad.Deny", SOUND_KEYPAD_WRONG );
}

void CFuncKeypad::Spawn( void )
{
	Precache();
	pev->solid = SOLID_BSP;
	pev->movetype = MOVETYPE_PUSH;
	SET_MODEL( edict(), GetModel( ));
	if( !Digits( ))
		ALERT( at_error, "func_keypad \"%s\": \"code\" needs 1 to %i digits\n", GetTargetname(), KEYPAD_DIGITS );
}

bool CFuncKeypad::InReach( CBasePlayer *pPlayer ) const
{
	// to the box, a wide panel has its middle far from its ends
	const Vector eye = pPlayer->EyePosition();
	Vector nearest;
	for( int i = 0; i < 3; i++ )
		nearest[i] = bound( pev->absmin[i], eye[i], pev->absmax[i] );
	return ( nearest - eye ).Length() <= KEYPAD_REACH;
}

void CFuncKeypad::Tell( CBasePlayer *pPlayer, int what )
{
	MESSAGE_BEGIN( MSG_ONE, gmsgKeypad, NULL, pPlayer->pev );
		WRITE_BYTE( what );
		WRITE_SHORT( entindex( ));
		WRITE_BYTE( Digits( ));
		WRITE_STRING( FStringNull( m_iszTitle ) ? "" : STRING( m_iszTitle ));
		// the code which was found, the client shows it if wanted; never on "hard"
		WRITE_STRING( m_bKnown && gSkillData.iSkillLevel != SKILL_HARD ? STRING( m_iszCode ) : "" );
	MESSAGE_END();
}

void CFuncKeypad::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	// the map can lock it again
	if( pCaller != pActivator || !pActivator || !pActivator->IsPlayer( ))
	{
		if( useType == USE_OFF || useType == USE_RESET )
			m_bSolved = false;
		return;
	}

	CBasePlayer *pPlayer = static_cast<CBasePlayer *>( pActivator );
	if( !IsUsefulFor( pPlayer ) || IsLockedByMaster( pPlayer ))
		return;

	if( m_bSolved && FBitSet( pev->spawnflags, SF_KEYPAD_STAYS_OPEN ))
	{
		SUB_UseTargets( pPlayer, USE_TOGGLE, 0 );
		return;
	}
	if( !Digits( ))
		return;
	EmitSoundScript( "Keypad.Open" );
	Tell( pPlayer, KEYPAD_OPEN );
}

void CFuncKeypad::Enter( CBasePlayer *pPlayer, const char *code )
{
	if( !IsUsefulFor( pPlayer ) || IsLockedByMaster( pPlayer ) || !Digits() || !InReach( pPlayer ) || gpGlobals->time < m_flNextTry )
		return;
	m_flNextTry = gpGlobals->time + 1.0f;	// guessing takes its time

	if( strcmp( code, STRING( m_iszCode )))
	{
		EmitSoundScript( "Keypad.Deny" );
		Tell( pPlayer, KEYPAD_WRONG );
		if( !FStringNull( m_iszFailTarget ))
			UTIL_FireTargets( STRING( m_iszFailTarget ), pPlayer, this, USE_TOGGLE, 0 );
		return;
	}

	m_bSolved = true;
	m_bKnown = true;
	EmitSoundScript( "Keypad.Accept" );
	Tell( pPlayer, KEYPAD_RIGHT );
	SUB_UseTargets( pPlayer, USE_TOGGLE, 0 );
}

void Keypad_Enter( CBasePlayer *pPlayer, int entity, const char *code )
{
	if( entity <= gpGlobals->maxClients || entity >= gpGlobals->maxEntities || !pPlayer->IsAlive( ))
		return;
	edict_t *edict = INDEXENT( entity );
	if( !edict || edict->free || !FClassnameIs( &edict->v, "func_keypad" ))
		return;
	CBaseEntity *keypad = CBaseEntity::Instance( edict );
	if( keypad )
		static_cast<CFuncKeypad *>( keypad )->Enter( pPlayer, code );
}

void Keypad_Reveal( const char *targetname )
{
	for( CBaseEntity *entity = NULL; ( entity = UTIL_FindEntityByTargetname( entity, targetname )) != NULL; )
	{
		if( FClassnameIs( entity->pev, "func_keypad" ))
			static_cast<CFuncKeypad *>( entity )->Reveal();
	}
}

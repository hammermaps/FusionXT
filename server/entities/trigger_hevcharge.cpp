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
/*
trigger_hevcharge.cpp - a zone which charges or drains the armor of the suit
From Spirit of Half-Life, with the armor limit of the player and a rate of its own.
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "locus.h"
#include "triggers.h"
#include "gamerules.h"

#define MAX_HEV_PLAYERS			32
#define SF_HEVCHARGE_START_OFF		BIT( 1 )	// the numbers of Spirit
#define SF_HEVCHARGE_NO_ANNOUNCE	BIT( 2 )

static const sound_script_default_t SOUND_CHARGE = { "TriggerHEVCharge.Charge", CHAN_STATIC, { "items/battery_pickup1.wav" }, 100.0f, 0.6f };
static const sound_script_default_t SOUND_DRAIN = { "TriggerHEVCharge.Drain", CHAN_STATIC, { "items/suitchargeno1.wav" }, 100.0f, 0.6f };

class CTriggerHevCharge : public CBaseTrigger
{
	DECLARE_CLASS( CTriggerHevCharge, CBaseTrigger );
public:
	void KeyValue( KeyValueData *pkvd );
	void Precache( void );
	void Spawn( void );
	void ChargeTouch( CBaseEntity *pOther );
	void AnnounceThink( void );
	STATE GetState( void ) override { return pev->solid == SOLID_TRIGGER ? STATE_ON : STATE_OFF; }

	DECLARE_DATADESC();

private:
	string_t	m_iszAmount;	// armor per step, negative drains
	float	m_flInterval = 0.5f;
	float	m_flNext[MAX_HEV_PLAYERS + 1] = {};
	EHANDLE	m_hAnnounce;
};

LINK_ENTITY_TO_CLASS( trigger_hevcharge, CTriggerHevCharge );

BEGIN_DATADESC( CTriggerHevCharge )
	DEFINE_FIELD( m_iszAmount, FIELD_STRING ),
	DEFINE_FIELD( m_flInterval, FIELD_FLOAT ),
	DEFINE_AUTO_ARRAY( m_flNext, FIELD_TIME ),
	DEFINE_FIELD( m_hAnnounce, FIELD_EHANDLE ),
	DEFINE_FUNCTION( ChargeTouch ),
	DEFINE_FUNCTION( AnnounceThink ),
END_DATADESC()

void CTriggerHevCharge::KeyValue( KeyValueData *pkvd )
{
	// "frags" is the name in Spirit
	if( FStrEq( pkvd->szKeyName, "amount" ) || FStrEq( pkvd->szKeyName, "frags" ))
	{
		m_iszAmount = ALLOC_STRING( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if( FStrEq( pkvd->szKeyName, "interval" ))
	{
		m_flInterval = Q_atof( KeyNumber( pkvd ));
		pkvd->fHandled = TRUE;
	}
	else BaseClass::KeyValue( pkvd );
}

void CTriggerHevCharge::Precache( void )
{
	PrecacheSoundScript( SOUND_CHARGE );
	PrecacheSoundScript( SOUND_DRAIN );
}

void CTriggerHevCharge::Spawn( void )
{
	Precache();
	InitTrigger();

	if( m_flInterval <= 0.0f )
		m_flInterval = 0.5f;

	SetTouch( &CTriggerHevCharge::ChargeTouch );
	SetThink( &CTriggerHevCharge::AnnounceThink );

	if( !FStringNull( pev->targetname ))
		SetUse( &CBaseTrigger::ToggleUse );

	if( FBitSet( pev->spawnflags, SF_HEVCHARGE_START_OFF ))
		pev->solid = SOLID_NOT;

	RelinkEntity();
}

void CTriggerHevCharge::ChargeTouch( CBaseEntity *pOther )
{
	if( !pOther->IsPlayer() || !pOther->IsAlive() || IsLockedByMaster( pOther ))
		return;

	CBasePlayer *pPlayer = static_cast<CBasePlayer *>( pOther );
	const int index = pPlayer->entindex();

	if( index < 1 || index > MAX_HEV_PLAYERS || !pPlayer->HasWeapon( WEAPON_SUIT ) || m_flNext[index] > gpGlobals->time )
		return;
	m_flNext[index] = gpGlobals->time + m_flInterval;

	float amount = 0.0f;
	if( !FStringNull( m_iszAmount ) && !TryCalcLocus_Ratio( this, pPlayer, STRING( m_iszAmount ), amount ))
		return;

	// TakeArmor keeps to the limit of the player
	if( !pPlayer->TakeArmor( amount, 0 ))
		return;

	EmitSoundScript(( amount > 0.0f ? SOUND_CHARGE : SOUND_DRAIN ).name );
	SUB_UseTargets( pPlayer, USE_TOGGLE, 0 );

	// the suit says the value once, when the charging has ended
	if( !g_pGameRules->IsMultiplayer() && !FBitSet( pev->spawnflags, SF_HEVCHARGE_NO_ANNOUNCE ))
	{
		m_hAnnounce = pPlayer;
		SetNextThink( m_flInterval + 0.5f );
	}
}

void CTriggerHevCharge::AnnounceThink( void )
{
	CBaseEntity *pEntity = m_hAnnounce;
	m_hAnnounce = NULL;

	if( !pEntity || !pEntity->IsPlayer( ))
		return;

	// the sentences go from 5 to 100 in steps of 5
	const int step = bound( 0, (int)( pEntity->pev->armorvalue + 0.5f ) / 5 - 1, 19 );
	char sentence[16];
	Q_snprintf( sentence, sizeof( sentence ), "!HEV_%dP", step );
	static_cast<CBasePlayer *>( pEntity )->SetSuitUpdate( sentence, FALSE, SUIT_REPEAT_OK );
}

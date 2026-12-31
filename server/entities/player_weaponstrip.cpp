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

player_weaponstrip.cpp - player_weaponstrip, split from player.cpp

*/

#include "extdll.h"
#include "util.h"

#include "cbase.h"
#include "entity_templates.h"
#include "player_templates.h"
#include "filesystem_utils.h"
#include "env_weather.h"
#include "player.h"
#include "monster_info.h"
#include "game_features.h"
#include "skill_values.h"
#include "trains.h"
#include "func_vehicle.h"
#include "nodes.h"
#include "weapon_templates.h"
#include "weapons.h"
#include "soundent.h"
#include "monsters.h"
#include "shake.h"
#include "decals.h"
#include "gamerules.h"
#include "game.h"
#include "hltv.h"
#include "user_messages.h"
#include "ropes/CRope.h"
#include "mathlib.h"
#include "weapons/egon.h"
#include "weapons/gauss.h"
#include "cycler_weapon.h"
#include "fx_flags.h"
#include <algorithm>
#include "safe_string.h"
#include "entity_templates.h"
#include "ai_utility.h"
#include "follow_trail.h"
#include "coop.h"


#define SF_REMOVE_SUIT	BIT( 0 )
#define SF_REMOVE_CYCLER	BIT( 1 )

#define MAX_STRIP_ENTRIES	32

class CStripWeapons : public CPointEntity
{
	DECLARE_CLASS( CStripWeapons, CPointEntity );
public:
	void	KeyValue( KeyValueData *pkvd );
	void	Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	void StripPlayer( CBasePlayer *pPlayer );

	DECLARE_DATADESC();

private:
	enum { STRIP_KEEP = 0, STRIP_WEAPON, STRIP_AMMO };

	void	AddEntry( const char *classname, int setting );
	void	Strip( CBasePlayer *pPlayer, const char *classname, int setting );

	// with entries only the named weapons are touched, without them everything goes
	string_t	m_iszNames[MAX_STRIP_ENTRIES];
	int	m_iSettings[MAX_STRIP_ENTRIES];
	int	m_iEntries = 0;
};

LINK_ENTITY_TO_CLASS( player_weaponstrip, CStripWeapons );

BEGIN_DATADESC( CStripWeapons )
	DEFINE_AUTO_ARRAY( m_iszNames, FIELD_STRING ),
	DEFINE_AUTO_ARRAY( m_iSettings, FIELD_INTEGER ),
	DEFINE_FIELD( m_iEntries, FIELD_INTEGER ),
END_DATADESC()

void CStripWeapons :: AddEntry( const char *classname, int setting )
{
	if( m_iEntries >= MAX_STRIP_ENTRIES )
	{
		ALERT( at_warning, "player_weaponstrip \"%s\": at most %d weapons\n", GetTargetname(), MAX_STRIP_ENTRIES );
		return;
	}

	m_iszNames[m_iEntries] = ALLOC_STRING( classname );
	m_iSettings[m_iEntries] = setting;
	m_iEntries++;
}

void CStripWeapons :: KeyValue( KeyValueData *pkvd )
{
	if( FStrEq( pkvd->szKeyName, "weapons" ))
	{
		char list[512], *next = list;
		Q_strncpy( list, pkvd->szValue, sizeof( list ));

		while( *next )
		{
			const size_t length = strcspn( next, " ,;" );
			const bool last = !next[length];
			next[length] = '\0';
			if( length )
				AddEntry( next, STRIP_WEAPON );
			next += length + ( last ? 0 : 1 );
		}
		pkvd->fHandled = TRUE;
	}
	else if( !strncmp( pkvd->szKeyName, "weapon_", 7 ))
	{
		AddEntry( pkvd->szKeyName, Q_atoi( KeyNumber( pkvd )));
		pkvd->fHandled = TRUE;
	}
	else BaseClass::KeyValue( pkvd );
}

void CStripWeapons :: Strip( CBasePlayer *pPlayer, const char *classname, int setting )
{
	CBasePlayerItem *pFound = NULL;

	for( CBasePlayerItem *pItem : pPlayer->m_rgpPlayerItems )
	{
		for( ; pItem && !pFound; pItem = pItem->m_pNext )
		{
			if( FClassnameIs( pItem->pev, classname ))
				pFound = pItem;
		}
	}

	if( !pFound || setting == STRIP_KEEP )
		return;

	if( setting == STRIP_AMMO )
	{
		CBasePlayerWeapon *pWeapon = static_cast<CBasePlayerWeapon *>( pFound );
		if( pWeapon->m_pWeaponContext->m_iClip > 0 )
			pWeapon->m_pWeaponContext->m_iClip = 0;

		for( int ammo : { pFound->PrimaryAmmoIndex(), pFound->SecondaryAmmoIndex() })
		{
			if( ammo >= 0 && ammo < MAX_AMMO_SLOTS )
				pPlayer->m_rgAmmo[ammo] = 0;
		}
		return;
	}

	const bool wasActive = pFound == pPlayer->m_pActiveItem;
	if( pFound == pPlayer->m_pLastItem )
		pPlayer->m_pLastItem = NULL;
	pPlayer->RemoveWeapon( pFound->iWeaponID( ));
	pFound->DestroyItem();

	if( !wasActive )
		return;

	for( CBasePlayerItem *pItem : pPlayer->m_rgpPlayerItems )
	{
		for( ; pItem; pItem = pItem->m_pNext )
		{
			if( pPlayer->SwitchWeapon( pItem ))
				return;
		}
	}
}

void CStripWeapons :: Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	CBasePlayer *players[COOP_MAX_PLAYERS];
	int count = 0;

	if (( pActivator && pActivator->IsPlayer( )) || !g_pGameRules->IsDeathmatch( ))
		count = Coop_TargetPlayers( pActivator, players );

	for( int i = 0; i < count; i++ )
		StripPlayer( players[i] );
}

void CStripWeapons :: StripPlayer( CBasePlayer *pPlayer )
{
	if( !m_iEntries )
	{
		pPlayer->RemoveAllItems( FBitSet( pev->spawnflags, SF_REMOVE_SUIT ), FBitSet( pev->spawnflags, SF_REMOVE_CYCLER ));
		return;
	}

	for( int i = 0; i < m_iEntries; i++ )
		Strip( pPlayer, STRING( m_iszNames[i] ), m_iSettings[i] );

	if( FBitSet( pev->spawnflags, SF_REMOVE_SUIT ))
		pPlayer->RemoveWeapon( WEAPON_SUIT );
}

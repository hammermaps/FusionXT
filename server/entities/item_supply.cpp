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
// item_supply of halflife-featureful: gives what "supply" of its template says
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "weapons.h"
#include "items.h"
#include "gamerules.h"
#include "entity_templates.h"
#include "entity_sounds.h"
#include "weapons/medkit.h"

static const sound_script_default_t SOUND_PICKUP = { "Supply.Pickup", CHAN_ITEM,
	{ "items/9mmclip1.wav" } };

class CItemSupply : public CItem
{
	DECLARE_CLASS( CItemSupply, CItem );
public:
	void Spawn( void )
	{
		Precache();
		SET_MODEL( edict(), Model());
		CItem::Spawn();
	}

	void Precache( void )
	{
		PRECACHE_MODEL( Model());
		PrecacheSoundScript( SOUND_PICKUP );
	}

	BOOL MyTouch( CBasePlayer *pPlayer );

private:
	char *Model( void ) { return (char *)( pev->model ? STRING( pev->model ) : "models/w_weaponbox.mdl" ); }
};

LINK_ENTITY_TO_CLASS( item_supply, CItemSupply );

BOOL CItemSupply::MyTouch( CBasePlayer *pPlayer )
{
	if( pPlayer->pev->deadflag != DEAD_NO )
		return FALSE;

	bool taken = false;

	const float health = EntityTemplates_SupplyHealth( this, 0.0f );
	if( health > 0.0f )
	{
		if( EntityTemplates_SupplyOverheal( this ))
		{
			// TakeHealth also ends the lasting damage, but stops at the full health
			const float before = pPlayer->pev->health;
			pPlayer->TakeHealth( health, DMG_GENERIC );
			pPlayer->pev->health = before + health;
			taken = true;
		}
		else
		{
			const float before = pPlayer->pev->health;
			if( pPlayer->TakeHealth( health, DMG_GENERIC ))
				taken = true;

			// what the player cannot use goes into the medkit
			const int rest = (int)( health - ( pPlayer->pev->health - before ));
			const int medicine = CBasePlayer::GetAmmoIndex( "Medicine" );
			if( rest > 0 && medicine > 0 && pPlayer->HasWeapon( WEAPON_MEDKIT ) && EntityTemplates_SupplyChargesMedkit( this ) &&
				pPlayer->GiveAmmo( rest, (char *)"Medicine", pPlayer->GetMaxAmmo( medicine )) != -1 )
				taken = true;
		}
	}

	const float armor = EntityTemplates_SupplyArmor( this, 0.0f );
	const bool overcharge = EntityTemplates_SupplyOvercharge( this );
	if( armor > 0.0f && ( pPlayer->HasWeapon( WEAPON_SUIT ) || !EntityTemplates_SupplyArmorNeedsSuit( this )) && ( overcharge || pPlayer->pev->armorvalue < pPlayer->MaxArmor()))
	{
		if( overcharge )
			pPlayer->pev->armorvalue += armor;
		else pPlayer->TakeArmor( armor );
		if( EntityTemplates_SupplyReportsArmor( this ))
			pPlayer->ReportArmor();
		taken = true;
	}

	for( const auto &[name, count] : EntityTemplates_SupplyAmmoList( this ))
	{
		const int index = pPlayer->GetAmmoIndex( name.c_str());
		if( index >= 0 && count > 0 && pPlayer->GiveAmmo( count, (char *)name.c_str(), pPlayer->GetMaxAmmo( index )) != -1 )
			taken = true;
	}

	// without a template or with nothing to add the item stays where it is
	if( !taken )
		return FALSE;

	pPlayer->NotifyPickup( GetClassname());
	PlayPickupSound( pPlayer, "Supply.Pickup" );

	if( g_pGameRules->ItemShouldRespawn( this ))
		Respawn();
	else UTIL_Remove( this );
	return TRUE;
}

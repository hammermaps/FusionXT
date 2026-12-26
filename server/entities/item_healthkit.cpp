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
#include "item_healthkit.h"
#include "entity_templates.h"
#include "entity_sounds.h"

LINK_ENTITY_TO_CLASS(item_healthkit, CHealthKit);
LINK_ENTITY_TO_CLASS( item_vial, CItemVial );

static const sound_script_default_t SOUND_PICKUP = { "HealthKit.Pickup", CHAN_ITEM,
	{ "items/smallmedkit1.wav" } };

void CHealthKit :: Spawn( void )
{
	Precache( );
	SET_MODEL( edict(), pev->model ? STRING( pev->model ) : "models/w_medkit.mdl" );

	CItem::Spawn();
}

void CHealthKit::Precache( void )
{
	PRECACHE_MODEL( pev->model ? STRING( pev->model ) : "models/w_medkit.mdl" );

	PrecacheSoundScript( SOUND_PICKUP );
}

float CHealthKit::Capacity( void ) const
{
	return EntityTemplates_SupplyHealth( this, gSkillData.healthkitCapacity );
}

BOOL CHealthKit::MyTouch( CBasePlayer *pPlayer )
{
	if ( pPlayer->pev->deadflag != DEAD_NO )
	{
		return FALSE;
	}

	const float amount = pev->health > 0.0f ? pev->health : Capacity();
	bool healed;
	if( EntityTemplates_SupplyOverheal( this ))
	{
		// TakeHealth also ends the lasting damage, but stops at the full health
		const float health = pPlayer->pev->health;
		pPlayer->TakeHealth( amount, DMG_GENERIC );
		pPlayer->pev->health = health + amount;
		healed = true;
	}
	else healed = pPlayer->TakeHealth( amount, DMG_GENERIC ) != 0;

	if( healed )
	{
		pPlayer->NotifyPickup( GetClassname( ));

		PlayPickupSound( pPlayer, "HealthKit.Pickup" );

		if ( g_pGameRules->ItemShouldRespawn( this ) )
		{
			Respawn();
		}
		else
		{
			UTIL_Remove(this);	
		}

		return TRUE;
	}

	return FALSE;
}
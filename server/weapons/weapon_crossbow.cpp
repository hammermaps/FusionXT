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

#include "weapon_crossbow.h"
#include "weapon_layer.h"
#include "weapons/crossbow.h"
#include "server_weapon_layer_impl.h"
#include "entity_sounds.h"

static const sound_script_default_t SOUND_HITBODY = { "Crossbow.HitBody", CHAN_BODY, { "weapons/xbow_hitbod1.wav", "weapons/xbow_hitbod2.wav" } };
static const sound_script_default_t SOUND_HITWORLD = { "Crossbow.HitWorld", CHAN_WEAPON, { "weapons/xbow_hit1.wav" }, 100.0f, { 0.95f, 1.0f } };
static const sound_script_default_t SOUND_RELOAD = { "Crossbow.Reload", CHAN_ITEM, { "weapons/xbow_reload1.wav" }, { 93.0f, 108.0f }, { 0.95f, 1.0f } };

LINK_ENTITY_TO_CLASS( weapon_crossbow, CCrossbow );

BEGIN_DATADESC( CCrossbow )
	//DEFINE_FIELD( m_fInZoom, FIELD_BOOLEAN ),
	//DEFINE_FIELD( m_fZoomInUse, FIELD_BOOLEAN ),
END_DATADESC()

CCrossbow::CCrossbow()
{
	auto layerImpl = std::make_unique<CServerWeaponLayerImpl>(this);
	auto contextImpl = std::make_unique<CCrossbowWeaponContext>(std::move(layerImpl));
	m_pWeaponContext = std::move(contextImpl);
}

void CCrossbow::Spawn( void )
{
	pev->classname = MAKE_STRING(CLASSNAME_STR(CROSSBOW_CLASSNAME));
	Precache( );
	SET_MODEL(ENT(pev), "models/w_crossbow.mdl");
	FallInit();// get ready to fall down.
}

int CCrossbow::AddToPlayer( CBasePlayer *pPlayer )
{
	if ( CBasePlayerWeapon::AddToPlayer( pPlayer ) )
	{
		pPlayer->NotifyWeaponPickup( m_pWeaponContext->m_iId );
		return TRUE;
	}
	return FALSE;
}

void CCrossbow::Precache( void )
{
	PrecacheSoundScript( SOUND_HITBODY );
	PrecacheSoundScript( SOUND_HITWORLD );
	PrecacheSoundScript( SOUND_RELOAD );
	PRECACHE_MODEL("models/w_crossbow.mdl");
	PRECACHE_MODEL("models/v_crossbow.mdl");
	PRECACHE_MODEL("models/p_crossbow.mdl");

	PRECACHE_SOUND("weapons/xbow_fire1.wav");
	PRECACHE_SOUND("weapons/xbow_reload1.wav");

	UTIL_PrecacheOther( "crossbow_bolt" );
}

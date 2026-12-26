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

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "weapons.h"
#include "player.h"

// boxes for the M249 and the sniper rifle
template<const char *const &Model, const char *const &Ammo, int Amount, int MaxCarry>
class CSimpleAmmo : public CBasePlayerAmmo
{
	DECLARE_CLASS( CSimpleAmmo, CBasePlayerAmmo );
public:
	void Spawn() override
	{
		Precache();
		SET_MODEL( edict(), Model );
		CBasePlayerAmmo::Spawn();
	}
	void Precache() override { PRECACHE_MODEL( Model ); }
	BOOL AddAmmo( CBaseEntity *pOther ) override
	{
		if( pOther->GiveAmmo( Amount, const_cast<char *>( Ammo ), MaxCarry ) == -1 )
			return FALSE;
		EmitSoundScript( "Ammo.Pickup" );
		return TRUE;
	}
};

static const char *const MODEL_556 = "models/w_saw_clip.mdl";
static const char *const NAME_556 = "556";
static const char *const MODEL_762 = "models/w_m40a1clip.mdl";
static const char *const NAME_762 = "762";

static const char *const MODEL_NAILS = "models/w_9mmARclip.mdl";
static const char *const NAME_NAILS = "nails";
static const char *const MODEL_GRENADES = "models/w_ARgrenade.mdl";
static const char *const NAME_GRENADES = "grenades";

using CNailsAmmo = CSimpleAmmo<MODEL_NAILS, NAME_NAILS, 30, NAILS_MAX_CARRY>;
using CGrenadeClipAmmo = CSimpleAmmo<MODEL_GRENADES, NAME_GRENADES, 6, GRENADES_MAX_CARRY>;
LINK_ENTITY_TO_CLASS( ammo_nails, CNailsAmmo );
LINK_ENTITY_TO_CLASS( ammo_grenadeclip, CGrenadeClipAmmo );
using CM249Ammo = CSimpleAmmo<MODEL_556, NAME_556, 50, _556_MAX_CARRY>;
using CSniperAmmo = CSimpleAmmo<MODEL_762, NAME_762, 5, _762_MAX_CARRY>;
LINK_ENTITY_TO_CLASS( ammo_556, CM249Ammo );
LINK_ENTITY_TO_CLASS( ammo_762, CSniperAmmo );

// ammo of the types that only weapon templates use (templates/weapons.json)
static const char *const MODEL_45ACP = "models/w_9mmARclip.mdl";
static const char *const NAME_45ACP = "45acp";
using C45AcpAmmo = CSimpleAmmo<MODEL_45ACP, NAME_45ACP, 30, 200>;
LINK_ENTITY_TO_CLASS( ammo_45acp, C45AcpAmmo );
static const char *const MODEL_57MM = "models/w_9mmARclip.mdl";
static const char *const NAME_57MM = "57mm";
using C57MmAmmo = CSimpleAmmo<MODEL_57MM, NAME_57MM, 30, 200>;
LINK_ENTITY_TO_CLASS( ammo_57mm, C57MmAmmo );
static const char *const MODEL_ROUNDS = "models/w_9mmARclip.mdl";
static const char *const NAME_ROUNDS = "rounds";
using CRoundsAmmo = CSimpleAmmo<MODEL_ROUNDS, NAME_ROUNDS, 30, 200>;
LINK_ENTITY_TO_CLASS( ammo_rounds, CRoundsAmmo );
static const char *const MODEL_FUEL = "models/w_gaussammo.mdl";
static const char *const NAME_FUEL = "fuel";
using CFuelAmmo = CSimpleAmmo<MODEL_FUEL, NAME_FUEL, 20, 100>;
LINK_ENTITY_TO_CLASS( ammo_fuel, CFuelAmmo );
static const char *const MODEL_CELLS = "models/w_gaussammo.mdl";
static const char *const NAME_CELLS = "cells";
using CCellsAmmo = CSimpleAmmo<MODEL_CELLS, NAME_CELLS, 20, 100>;
LINK_ENTITY_TO_CLASS( ammo_cells, CCellsAmmo );
static const char *const MODEL_SLUGS = "models/w_shotbox.mdl";
static const char *const NAME_SLUGS = "slugs";
using CSlugsAmmo = CSimpleAmmo<MODEL_SLUGS, NAME_SLUGS, 10, 100>;
LINK_ENTITY_TO_CLASS( ammo_slugs, CSlugsAmmo );
static const char *const MODEL_CHARGES = "models/w_gaussammo.mdl";
static const char *const NAME_CHARGES = "charges";
using CChargesAmmo = CSimpleAmmo<MODEL_CHARGES, NAME_CHARGES, 5, 10>;
LINK_ENTITY_TO_CLASS( ammo_charges, CChargesAmmo );

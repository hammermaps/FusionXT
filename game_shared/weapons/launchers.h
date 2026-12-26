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


#pragma once
#include "gun.h"

#define WEAPON_NAILGUN			21
#define WEAPON_GRENADELAUNCHER		34

extern const gun_params_t g_nailgunParams;
extern const gun_params_t g_grenadeLauncherParams;

// shoots nails straight from the carried ammo
class CNailgunWeaponContext : public CGunWeaponContext
{
public:
	explicit CNailgunWeaponContext( std::unique_ptr<IWeaponLayer> &&layer );

	int GetItemInfo( ItemInfo *p ) const override;
	void Reload() override {}

protected:
	bool HasRound() const override;
	void SpendRound() override;
};

// takes one round after the other; a shot ends the reload
class CGrenadeLauncherWeaponContext : public CGunWeaponContext
{
public:
	explicit CGrenadeLauncherWeaponContext( std::unique_ptr<IWeaponLayer> &&layer );

	void PrimaryAttack() override;
	void Reload() override;
	void WeaponIdle() override;

private:
	// kept in m_fInSpecialReload, which is predicted
	enum { CLOSED = 0, OPEN, LOADING };
};

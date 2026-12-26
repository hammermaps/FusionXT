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


#include "launchers.h"
#include "const.h"

#ifndef CLIENT_DLL
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "player.h"
#else
#define LOUD_GUN_VOLUME		0
#define NORMAL_GUN_VOLUME	0
#define BRIGHT_GUN_FLASH	0
#define NORMAL_GUN_FLASH	0
#endif

enum nailgun_e
{
	NAILGUN_LONGIDLE = 0,
	NAILGUN_IDLE1,
	NAILGUN_LAUNCH,
	NAILGUN_RELOAD,
	NAILGUN_DEPLOY,
	NAILGUN_FIRE1,
	NAILGUN_FIRE2,
	NAILGUN_FIRE3
};

enum grenadelauncher_e
{
	LAUNCHER_IDLE = 0,
	LAUNCHER_FIRE = 2,
	LAUNCHER_RELOAD_DOWN = 4,
	LAUNCHER_RELOAD_UP = 5,
	LAUNCHER_DRAW = 8,
	LAUNCHER_HOLSTER = 10
};

static const float OPEN_TIME = 0.1f;
static const float ROUND_TIME = 2.0f / 3.0f;
static const float CLOSE_TIME = 0.6f;

static gun_params_t MakeNailgun()
{
	gun_params_t p = {};
	p.name = "weapon_nailgun";
	p.id = WEAPON_NAILGUN;
	p.slot = 3;
	p.position = 9;
	p.weight = 15;
	p.ammo = "nails";
	p.maxCarry = NAILS_MAX_CARRY;
	p.maxClip = WEAPON_NOCLIP;
	p.viewModel = "models/v_nailgun.mdl";
	p.worldModel = "models/w_weaponbox.mdl";
	p.playerModel = "models/p_nailgun.mdl";
	p.animExt = "mp5";
	p.drawAnim = NAILGUN_DEPLOY;
	p.holsterAnim = NAILGUN_LONGIDLE;
	p.idle[0] = { NAILGUN_LONGIDLE, 0.5f, 36.0f / 8.0f };
	p.idle[1] = { NAILGUN_IDLE1, 0.5f, 36.0f / 35.0f };
	p.fireAnims[0] = NAILGUN_FIRE1;
	p.fireAnims[1] = NAILGUN_FIRE2;
	p.fireAnims[2] = NAILGUN_FIRE3;
	p.numFireAnims = 3;
	p.fireLastAnim = -1;
	p.fireSound = "weapons/airgun_1.wav";
	p.minVolume = 0.95f;
	p.minPitch = 93;
	p.maxPitch = 124;
	p.damage = "plr_nail";
	p.normal = { 0.0f, 0.1f };
	p.alt = p.normal;
	p.multiplayerSpread = 1.0f;
	p.autoaim = AUTOAIM_5DEGREES;
	p.volume = NORMAL_GUN_VOLUME;
	p.flash = NORMAL_GUN_FLASH;
	p.punchPitch[0] = p.punchPitch[1] = -1.0f;
	p.fireIdle = 1.0f;
	p.reloadAnim = p.reloadEmptyAnim = p.endReloadAnim = -1;
	p.projectile = "nail";
	p.muzzle = Vector( 0.0f, 2.0f, -4.0f );
	p.underwater = true;
	return p;
}

static gun_params_t MakeGrenadeLauncher()
{
	gun_params_t p = {};
	p.name = "weapon_grenadelauncher";
	p.id = WEAPON_GRENADELAUNCHER;
	p.slot = 3;
	p.position = 8;
	p.weight = 20;
	p.ammo = "grenades";
	p.maxCarry = GRENADES_MAX_CARRY;
	p.maxClip = 6;
	p.viewModel = "models/v_glauncher.mdl";
	p.worldModel = "models/w_weaponbox.mdl";
	p.playerModel = "models/p_glauncher.mdl";
	p.animExt = "mp5";
	p.drawAnim = LAUNCHER_DRAW;
	p.holsterAnim = LAUNCHER_HOLSTER;
	p.idle[0] = { LAUNCHER_IDLE, 1.0f, 3.6f };
	p.fireAnims[0] = LAUNCHER_FIRE;
	p.numFireAnims = 1;
	p.fireLastAnim = -1;
	p.fireSound = "weapons/glauncher.wav";
	p.minVolume = 0.7f;
	p.minPitch = p.maxPitch = 100;
	p.damage = "plr_hand_grenade";
	p.normal = { 0.0f, 0.6f };
	p.alt = p.normal;
	p.multiplayerSpread = 1.0f;
	p.autoaim = AUTOAIM_5DEGREES;
	p.volume = LOUD_GUN_VOLUME;
	p.flash = BRIGHT_GUN_FLASH;
	p.fireIdle = 0.6f;
	p.reloadAnim = p.reloadEmptyAnim = p.endReloadAnim = -1;
	p.projectile = "grenaderound";
	p.muzzle = Vector( 8.0f, 8.0f, -16.0f );
	p.underwater = true;
	return p;
}

const gun_params_t g_nailgunParams = MakeNailgun();
const gun_params_t g_grenadeLauncherParams = MakeGrenadeLauncher();

CNailgunWeaponContext::CNailgunWeaponContext( std::unique_ptr<IWeaponLayer> &&layer ) :
	CGunWeaponContext( std::move( layer ), g_nailgunParams )
{
	m_iClip = -1;
	m_iDefaultAmmo = 50;
}

int CNailgunWeaponContext::GetItemInfo( ItemInfo *p ) const
{
	CGunWeaponContext::GetItemInfo( p );
	p->iMaxClip = WEAPON_NOCLIP;
	return 1;
}

bool CNailgunWeaponContext::HasRound() const
{
	return m_pLayer->GetPlayerAmmo( m_iPrimaryAmmoType ) > 0;
}

void CNailgunWeaponContext::SpendRound()
{
	m_pLayer->SetPlayerAmmo( m_iPrimaryAmmoType, m_pLayer->GetPlayerAmmo( m_iPrimaryAmmoType ) - 1 );
}

CGrenadeLauncherWeaponContext::CGrenadeLauncherWeaponContext( std::unique_ptr<IWeaponLayer> &&layer ) :
	CGunWeaponContext( std::move( layer ), g_grenadeLauncherParams )
{
}

void CGrenadeLauncherWeaponContext::PrimaryAttack()
{
	if( m_fInSpecialReload != CLOSED && m_iClip > 0 )
		m_fInSpecialReload = CLOSED;
	CGunWeaponContext::PrimaryAttack();
}

// called again and again while the weapon is open, one step each time the last one is over
void CGrenadeLauncherWeaponContext::Reload()
{
	const float now = m_pLayer->GetWeaponTimeBase( UsePredicting( ));
	if( m_flNextPrimaryAttack > now )
		return;		// the kick of the last shot

	const int carried = m_pLayer->GetPlayerAmmo( m_iPrimaryAmmoType );
	if( m_fInSpecialReload == CLOSED )
	{
		if( carried <= 0 || m_iClip >= m_params.maxClip )
			return;
		SendWeaponAnim( LAUNCHER_RELOAD_DOWN );
		m_fInSpecialReload = OPEN;
		m_flTimeWeaponIdle = now + OPEN_TIME;
		return;
	}

	if( m_flTimeWeaponIdle > now )
		return;

	if( m_fInSpecialReload == LOADING && carried > 0 )
	{
		m_iClip++;
		m_pLayer->SetPlayerAmmo( m_iPrimaryAmmoType, carried - 1 );
	}

	if( m_iClip < m_params.maxClip && m_pLayer->GetPlayerAmmo( m_iPrimaryAmmoType ) > 0 )
	{
		m_fInSpecialReload = LOADING;
		m_flTimeWeaponIdle = now + ROUND_TIME;
		return;
	}

	m_fInSpecialReload = CLOSED;
	SendWeaponAnim( LAUNCHER_RELOAD_UP );
	m_flNextPrimaryAttack = GetNextPrimaryAttackDelay( CLOSE_TIME );
	m_flTimeWeaponIdle = now + CLOSE_TIME;
}

void CGrenadeLauncherWeaponContext::WeaponIdle()
{
	if( m_fInSpecialReload != CLOSED )
		Reload();
	else
		CGunWeaponContext::WeaponIdle();
}

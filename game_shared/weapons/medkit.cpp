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


// The medkit. Ported from halflife-featureful.

#include "medkit.h"
#include "weaponinfo.h"
#include "const.h"

#ifndef CLIENT_DLL
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "player.h"
#include "skill_values.h"
#include "user_messages.h"
#endif

const medkit_params_t g_medkitParams = { WEAPON_MEDKIT, 4, "weapon_medkit", "Medicine", MEDICINE_MAX_CARRY, 50,
	"models/v_medkit.mdl", "models/p_medkit.mdl", "models/w_medkit.mdl", { 0, 1, 2, 3, 4, 5 },
	"plr_medkitshot", false, false, "Medkit.Heal", "Medkit.HealSelf", "Medkit.Refuse" };
const medkit_params_t g_kmedkitParams = { WEAPON_KMEDKIT, 7, "weapon_kmedkit", "Medkit", 3, 1,
	"models/v_kmedkit.mdl", "models/p_kmedkit.mdl", "models/w_kmedkit.mdl", { 0, 2, 3, 4, 5, 6 },
	"plr_kmedkit", true, true, "KMedkit.Heal", "KMedkit.Report", "KMedkit.Refuse" };

CMedkitWeaponContext::CMedkitWeaponContext( std::unique_ptr<IWeaponLayer> &&layer, const medkit_params_t &params ) :
	CBaseWeaponContext( std::move( layer )),
	m_params( params )
{
	m_iId = params.id;
	m_iClip = -1;
	m_iDefaultAmmo = params.defaultGive;
}

int CMedkitWeaponContext::GetItemInfo( ItemInfo *p ) const
{
	p->pszName = m_params.name;
	p->pszAmmo1 = m_params.ammo;
	p->iMaxAmmo1 = m_params.maxCarry;
	p->pszAmmo2 = NULL;
	p->iMaxAmmo2 = -1;
	p->iMaxClip = WEAPON_NOCLIP;
	p->iFlags = 0;
	p->iSlot = 0;
	p->iPosition = m_params.position;
	p->iId = m_iId;
	p->iWeight = -1;
	return 1;
}

bool CMedkitWeaponContext::Deploy()
{
	m_iHealing = 0;
	return DefaultDeploy( const_cast<char *>( m_params.viewModel ), const_cast<char *>( m_params.playerModel ),
		m_params.anim.draw, const_cast<char *>( "trip" ));
}

void CMedkitWeaponContext::Holster()
{
	m_iHealing = 0;
	m_pLayer->SetPlayerNextAttackTime( m_pLayer->GetWeaponTimeBase( UsePredicting( )) + 0.5f );
	SendWeaponAnim( m_params.anim.holster );
}

#ifndef CLIENT_DLL
// an ally or another player who is hurt
CBaseEntity *CMedkitWeaponContext::FindPatient( float range )
{
	CBasePlayer *player = m_pLayer->GetWeaponEntity()->m_pPlayer;
	UTIL_MakeVectors( player->pev->v_angle );
	const Vector start = player->GetGunPosition();
	const Vector end = start + gpGlobals->v_forward * range;

	TraceResult tr;
	UTIL_TraceLine( start, end, dont_ignore_monsters, player->edict(), &tr );
	if( tr.flFraction >= 1.0f )
		UTIL_TraceHull( start, end, dont_ignore_monsters, head_hull, player->edict(), &tr );
	if( tr.flFraction >= 1.0f || FNullEnt( tr.pHit ))
		return NULL;

	CBaseEntity *entity = CBaseEntity::Instance( tr.pHit );
	if( !entity || !entity->IsAlive() || entity->pev->health >= entity->pev->max_health )
		return NULL;
	if( entity->IsPlayer( ))
		return entity;

	CBaseMonster *monster = entity->MyMonsterPointer();
	const bool ally = monster && monster->IRelationship( player ) == R_AL;
	return ally && monster->BloodColor() != DONT_BLEED ? entity : NULL;
}

// the client predicts no animations of this weapon, so they go past the prediction
void CMedkitWeaponContext::Animate( int anim )
{
	CBasePlayer *player = m_pLayer->GetWeaponEntity()->m_pPlayer;
	player->pev->weaponanim = anim;
	MESSAGE_BEGIN( MSG_ONE, SVC_WEAPONANIM, NULL, player->pev );
		WRITE_BYTE( anim );
		WRITE_BYTE( 0 );
	MESSAGE_END();
}

void CMedkitWeaponContext::Heal()
{
	CBasePlayer *player = m_pLayer->GetWeaponEntity()->m_pPlayer;
	const bool self = m_iHealing == 2;
	CBaseEntity *patient = self ? player : FindPatient( 48.0f );
	m_iHealing = 0;
	if( !patient )
		return;

	const int missing = (int)ceilf( patient->pev->max_health - patient->pev->health );
	const int ammo = m_pLayer->GetPlayerAmmo( m_iPrimaryAmmoType );
	const int amount = Q_min( Q_min( (int)SkillValue( m_params.skill ), m_params.charges ? ( ammo > 0 ? missing : 0 ) : ammo ), missing );
	if( amount <= 0 || !patient->TakeHealth( amount, DMG_GENERIC ))
		return;

	m_pLayer->SetPlayerAmmo( m_iPrimaryAmmoType, ammo - ( m_params.charges ? 1 : amount ));
	if( !self )
		player->SetAnimation( PLAYER_ATTACK1 );
	player->EmitSoundScript( self ? m_params.selfSound : m_params.healSound );
}

// how the one in front of the player is doing
void CMedkitWeaponContext::Report()
{
	CBasePlayer *player = m_pLayer->GetWeaponEntity()->m_pPlayer;
	UTIL_MakeVectors( player->pev->v_angle );
	TraceResult tr;
	UTIL_TraceHull( player->GetGunPosition(), player->GetGunPosition() + gpGlobals->v_forward * 64.0f, dont_ignore_monsters, head_hull, player->edict(), &tr );
	CBaseEntity *entity = tr.flFraction < 1.0f && !FNullEnt( tr.pHit ) ? CBaseEntity::Instance( tr.pHit ) : nullptr;
	CBaseMonster *monster = entity ? entity->MyMonsterPointer() : nullptr;
	if( !monster || !monster->IsAlive() || monster->pev->max_health <= 0 || monster->IRelationship( player ) != R_AL )
	{
		player->EmitSoundScript( m_params.refuseSound );
		return;
	}
	Animate( m_params.anim.shortUse );
	player->EmitSoundScript( m_params.selfSound );
	UTIL_ShowMessage( UTIL_VarArgs( "Health: %d%%", (int)( monster->pev->health * 100.0f / monster->pev->max_health )), player );
}
#endif

void CMedkitWeaponContext::PrimaryAttack()
{
#ifndef CLIENT_DLL
	const float now = m_pLayer->GetWeaponTimeBase( UsePredicting( ));
	if( m_pLayer->GetPlayerAmmo( m_iPrimaryAmmoType ) <= 0 || !FindPatient( 32.0f ))
	{
		m_pLayer->GetWeaponEntity()->m_pPlayer->EmitSoundScript( m_params.refuseSound );
		m_flNextPrimaryAttack = GetNextPrimaryAttackDelay( 0.8f );
		return;
	}

	Animate( m_params.anim.shortUse );
	m_iHealing = 1;
	m_flHealTime = 0.4f;
	m_flNextPrimaryAttack = GetNextPrimaryAttackDelay( 2.0f );
	m_flNextSecondaryAttack = now + 2.0f;
	m_flTimeWeaponIdle = now + 5.0f;
#endif
}

void CMedkitWeaponContext::SecondaryAttack()
{
#ifndef CLIENT_DLL
	const float now = m_pLayer->GetWeaponTimeBase( UsePredicting( ));
	CBasePlayer *player = m_pLayer->GetWeaponEntity()->m_pPlayer;
	if( m_params.reports )
	{
		Report();
		m_flNextSecondaryAttack = now + 2.0f;
		return;
	}
	if( m_pLayer->GetPlayerAmmo( m_iPrimaryAmmoType ) <= 0 || player->pev->health >= player->pev->max_health )
	{
		player->EmitSoundScript( m_params.refuseSound );
		m_flNextSecondaryAttack = now + 0.8f;
		return;
	}

	Animate( m_params.anim.longUse );
	m_iHealing = 2;
	m_flHealTime = 1.0f;
	m_flNextPrimaryAttack = GetNextPrimaryAttackDelay( 3.0f );
	m_flNextSecondaryAttack = now + 3.0f;
	m_flTimeWeaponIdle = now + 5.0f;
#endif
}

void CMedkitWeaponContext::ItemPostFrame()
{
#ifndef CLIENT_DLL
	if( m_iHealing && m_flHealTime <= 0.0f )
		Heal();
#endif
	CBaseWeaponContext::ItemPostFrame();
}

void CMedkitWeaponContext::WeaponIdle()
{
	if( m_flTimeWeaponIdle > m_pLayer->GetWeaponTimeBase( UsePredicting( )))
		return;

	const bool longIdle = m_pLayer->GetRandomFloat( m_pLayer->GetRandomSeed(), 0.0f, 1.0f ) < 0.75f;
	SendWeaponAnim( longIdle ? m_params.anim.longIdle : m_params.anim.idle );
	m_flTimeWeaponIdle = m_pLayer->GetWeaponTimeBase( UsePredicting( )) + ( longIdle ? 72.0f : 36.0f ) / 30.0f;
}

void CMedkitWeaponContext::ReadData( const weapon_data_s &data )
{
	m_iHealing = data.iuser1;
	m_flHealTime = data.fuser1;
}

void CMedkitWeaponContext::WriteData( weapon_data_s &data ) const
{
	data.iuser1 = m_iHealing;
	data.fuser1 = m_flHealTime;
}

void CMedkitWeaponContext::UpdateTimers( float time )
{
	m_flHealTime = Q_max( m_flHealTime - time, -1.0f );
}

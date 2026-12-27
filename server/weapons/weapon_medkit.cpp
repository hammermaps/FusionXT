/*
weapon_medkit.cpp - the entity of the medkit, see game_shared/weapons/medkit.h
Copyright (C) 2026 PrimeXT contributors
Derived from halflife-featureful, Half Life 1 SDK license (LICENSES/Half-Life-1-SDK.txt):
Half Life 1 SDK Copyright(c) Valve Corp. Free distribution only.
SPDX-License-Identifier: LicenseRef-Half-Life-1-SDK
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "weapons.h"
#include "player.h"
#include "weapons/medkit.h"
#include "server_weapon_layer_impl.h"

static const sound_script_default_t SOUNDS_MEDKIT[] =
{
	{ "Medkit.Heal", CHAN_WEAPON, { "items/medshot4.wav" } },
	{ "Medkit.HealSelf", CHAN_WEAPON, { "items/medshot5.wav" } },
	{ "Medkit.Refuse", CHAN_WEAPON, { "items/medshotno1.wav" } },
};

static const sound_script_default_t SOUNDS_KMEDKIT[] =
{
	{ "KMedkit.Heal", CHAN_WEAPON, { "weapons/kmedkit_heal.wav" } },
	{ "KMedkit.Report", CHAN_WEAPON, { "weapons/kmedkit_sayhealth.wav" } },
	{ "KMedkit.Refuse", CHAN_WEAPON, { "weapons/kmedkit_miss.wav" } },
};

class CMedkit : public CBasePlayerWeapon
{
	DECLARE_CLASS( CMedkit, CBasePlayerWeapon );
public:
	explicit CMedkit( const medkit_params_t &params = g_medkitParams ) : m_params( params )
	{
		m_pWeaponContext = std::make_unique<CMedkitWeaponContext>( std::make_unique<CServerWeaponLayerImpl>( this ), params );
	}

	void Spawn() override
	{
		Precache();
		SET_MODEL( edict(), m_params.worldModel );
		FallInit();
	}

	void Precache() override
	{
		PRECACHE_MODEL( m_params.viewModel );
		PRECACHE_MODEL( m_params.worldModel );
		PRECACHE_MODEL( m_params.playerModel );
		for( const sound_script_default_t &sound : SOUNDS_MEDKIT )
			PrecacheSoundScript( sound );
		if( m_params.id == WEAPON_KMEDKIT )
		{
			for( const sound_script_default_t &sound : SOUNDS_KMEDKIT )
				PrecacheSoundScript( sound );
		}
	}

	int AddToPlayer( CBasePlayer *pPlayer ) override
	{
		if( !BaseClass::AddToPlayer( pPlayer ))
			return FALSE;
		pPlayer->NotifyWeaponPickup( m_pWeaponContext->m_iId );
		return TRUE;
	}

private:
	const medkit_params_t &m_params;
};
LINK_ENTITY_TO_CLASS( weapon_medkit, CMedkit );

class CKMedkit : public CMedkit
{
public:
	CKMedkit() : CMedkit( g_kmedkitParams ) {}
};
LINK_ENTITY_TO_CLASS( weapon_kmedkit, CKMedkit );

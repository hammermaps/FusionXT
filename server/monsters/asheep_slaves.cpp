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
// The creatures of Azure Sheep which attack like a Vortigaunt: the panther and the slave of the experiments.
// Ported from Azure Sheep.

#include "islave.h"
#include "entity_sounds.h"
#include "skill_values.h"
#include "filesystem_utils.h"

static const sound_script_default_t PANTHER_ALERT = { "Panther.Alert", CHAN_WEAPON,
	{ "panther/p_alert1.wav", "panther/p_alert2.wav", "panther/p_alert3.wav" } };
static const sound_script_default_t PANTHER_IDLE = { "Panther.Idle", CHAN_WEAPON,
	{ "panther/p_idle1.wav", "panther/p_idle2.wav", "panther/p_idle3.wav" } };
static const sound_script_default_t PANTHER_PAIN = { "Panther.Pain", CHAN_WEAPON, { "panther/p_pain1.wav", "panther/p_pain2.wav" } };
static const sound_script_default_t PANTHER_DIE = { "Panther.Die", CHAN_VOICE, { "panther/p_die1.wav", "panther/p_die2.wav" } };
static const sound_script_default_t PANTHER_POWERUP = { "Panther.ZapPowerup", CHAN_WEAPON, { "panther/p_zap1.wav", "panther/p_zap2.wav" } };
static const sound_script_default_t PANTHER_SHOOT = { "Panther.ZapShoot", CHAN_WEAPON, { "panther/p_shoot1.wav" }, { 130, 160 } };
static const sound_script_default_t PANTHER_ELECTRO = { "Panther.Electro", CHAN_STATIC, { "panther/p_electro1.wav" } };
static const sound_script_default_t PANTHER_HIT = { "Panther.AttackHit", CHAN_WEAPON,
	{ "panther/pclaw_strike1.wav", "panther/pclaw_strike2.wav", "panther/pclaw_strike3.wav" } };
static const sound_script_default_t PANTHER_MISS = { "Panther.AttackMiss", CHAN_WEAPON,
	{ "panther/pclaw_miss1.wav", "panther/pclaw_miss2.wav" } };
static const sound_script_default_t EXPSLAVE_SHOOT = { "ExpSlave.ZapShoot", CHAN_WEAPON, { "hassault/hw_shoot1.wav" }, { 130, 160 } };

static const sound_script_default_t *const PANTHER_SOUNDS[] = { &PANTHER_ALERT, &PANTHER_IDLE, &PANTHER_PAIN, &PANTHER_DIE,
	&PANTHER_POWERUP, &PANTHER_SHOOT, &PANTHER_ELECTRO, &PANTHER_HIT, &PANTHER_MISS };

// a big beast which claws and throws lightning, and neither calls nor heals anybody
class CPanther : public CISlave
{
	DECLARE_CLASS( CPanther, CISlave );
public:
	const char *DefaultModel( void ) override { return fs::FileExists( "models/panther.mdl" ) ? "models/panther.mdl" : "models/islave.mdl"; }
	float DefaultHealth( void ) override { return GetSkillValue( "panther_health" ); }
	float ClawDamage( void ) override { return GetSkillValue( "panther_dmg_claw" ); }
	float ClawRakeDamage( void ) override { return GetSkillValue( "panther_dmg_clawrake" ); }
	float ZapDamage( void ) override { return GetSkillValue( "panther_dmg_zap" ); }
	bool IsDisplaceable( void ) const override { return false; }
	BOOL CheckRangeAttack2( float flDot, float flDist ) override { return FALSE; }

	const char *Voice( const char *standard ) override
	{
		const char *what = strchr( standard, '.' );
		for( const sound_script_default_t *sound : PANTHER_SOUNDS )
		{
			if( what && FStrEq( strchr( sound->name, '.' ), what ))
				return sound->name;
		}
		return standard;
	}

	void Precache( void ) override
	{
		BaseClass::Precache();
		for( const sound_script_default_t *sound : PANTHER_SOUNDS )
			PrecacheSoundScript( *sound );
	}

	void Spawn( void ) override
	{
		BaseClass::Spawn();
		UTIL_SetSize( pev, Vector( -36, -36, 0 ), Vector( 36, 36, 66 ));
		m_voicePitch = 100;
	}

	void SetObjectCollisionBox( void ) override
	{
		pev->absmin = GetAbsOrigin() + Vector( -70, -70, 0 );
		pev->absmax = GetAbsOrigin() + Vector( 70, 70, 100 );
	}
};

LINK_ENTITY_TO_CLASS( monster_alien_panther, CPanther );

// a weakened Vortigaunt out of the laboratory: red blood, violet lightning
class CExpAlienSlave : public CISlave
{
	DECLARE_CLASS( CExpAlienSlave, CISlave );
public:
	const char *DefaultModel( void ) override { return fs::FileExists( "models/sslave.mdl" ) ? "models/sslave.mdl" : "models/islave.mdl"; }
	float DefaultHealth( void ) override { return GetSkillValue( "exp_slave_health" ); }
	float ClawDamage( void ) override { return GetSkillValue( "exp_slave_dmg_claw" ); }
	float ClawRakeDamage( void ) override { return GetSkillValue( "exp_slave_dmg_clawrake" ); }
	float ZapDamage( void ) override { return GetSkillValue( "exp_slave_dmg_zap" ); }
	BOOL HasHumanGibs( void ) override { return TRUE; }
	const char *Voice( const char *standard ) override { return FStrEq( standard, "Vortigaunt.ZapShoot" ) ? EXPSLAVE_SHOOT.name : standard; }

	void Precache( void ) override
	{
		BaseClass::Precache();
		PrecacheSoundScript( EXPSLAVE_SHOOT );
	}

	void Spawn( void ) override
	{
		BaseClass::Spawn();
		m_bloodColor = BLOOD_COLOR_RED;
		m_voicePitch = RANDOM_LONG( 110, 120 );
	}

	CBeam *CreateBeam( const visual_default_t &standard, const visual_default_t &colour ) override
	{
		CBeam *pBeam = BaseClass::CreateBeam( standard, colour );
		if( pBeam )
			pBeam->SetColor( 240, 150, 230 );
		return pBeam;
	}
};

LINK_ENTITY_TO_CLASS( monster_exp_alien_slave, CExpAlienSlave );

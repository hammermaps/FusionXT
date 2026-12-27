/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
// Armed humans of Azure Sheep: the special forces with M41A or Beretta and the terrorists
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "hgrunt.h"
#include "entity_sounds.h"
#include "skill_values.h"

constexpr int SPFORCE_BERETTA = HGRUNT_SHOTGUN;	// the same flag of the map
constexpr int BERETTA_CLIP = 15;

enum { GROUP_HEAD = 1, GROUP_GUN = 2 };
enum { HEAD_MASK = 0, HEAD_OF_BERETTA = 2, HEAD_OF_LAUNCHER = 3 };
enum { GUN_M41A = 0, GUN_BERETTA = 1, GUN_GONE = 2 };

// they talk and fight like the soldiers of the HECU and leave them alone
class CSpForce : public CHGrunt
{
	DECLARE_CLASS( CSpForce, CHGrunt );
public:
	void Shoot( void ) override;
	void Shotgun( void ) override;
	int IRelationship( CBaseEntity *pTarget ) override;

protected:
	const char *DefaultModel( void ) override { return "models/spforce.mdl"; }
	float DefaultHealth( void ) override { return GetSkillValue( "spforce_health" ); }
	float KickDamage( void ) override { return GetSkillValue( "spforce_kick" ); }
	void Equip( void ) override;
	void PrecacheSounds( void ) override;
	const char *SoundName( Sound sound ) override;
	const char *ShootSequence( void ) override { return m_fStanding ? "standing_mp5" : "crouching_mp5"; }
	const char *GunToDrop( void ) override { return HasWeapon( SPFORCE_BERETTA ) ? "weapon_beretta" : "weapon_9mmm41a"; }
	bool HasGun( void ) override { return GetBodygroup( GROUP_GUN ) != GUN_GONE; }
	void HideGun( void ) override { SetBodygroup( GROUP_GUN, GUN_GONE ); }
};

LINK_ENTITY_TO_CLASS( monster_human_spforce, CSpForce );

static const sound_script_default_t SOUND_PAIN = { "SpForce.Pain", CHAN_VOICE,
	{ "hgrunt/gr_pain1.wav", "hgrunt/gr_pain2.wav", "hgrunt/gr_pain3.wav", "hgrunt/gr_pain4.wav", "hgrunt/gr_pain5.wav" } };
static const sound_script_default_t SOUND_DIE = { "SpForce.Die", CHAN_VOICE,
	{ "hgrunt/gr_die1.wav", "hgrunt/gr_die2.wav", "hgrunt/gr_die3.wav" } };
static const sound_script_default_t SOUND_RELOAD = { "SpForce.Reload", CHAN_WEAPON, { "spforce/spf_reload1.wav", "spforce/spf_reload2.wav" } };
static const sound_script_default_t SOUND_M41A = { "SpForce.M41A", CHAN_WEAPON, { "weapons/m41ahks1.wav", "weapons/m41ahks2.wav" } };
static const sound_script_default_t SOUND_LAUNCH = { "SpForce.GrenadeLaunch", CHAN_WEAPON,
	{ "weapons/m41aglauncher.wav", "weapons/m41aglauncher2.wav" }, 0.8f };
static const sound_script_default_t SOUND_BERETTA = { "SpForce.Beretta", CHAN_WEAPON, { "weapons/beretta_fire1.wav" } };

void CSpForce::PrecacheSounds( void )
{
	BaseClass::PrecacheSounds();	// pain and death of the grunt
	PrecacheSoundScript( SOUND_PAIN );
	PrecacheSoundScript( SOUND_DIE );
	PrecacheSoundScript( SOUND_RELOAD );
	PrecacheSoundScript( SOUND_M41A );
	PrecacheSoundScript( SOUND_LAUNCH );
	PrecacheSoundScript( SOUND_BERETTA );
	UTIL_PrecacheOther( "weapon_beretta" );
	UTIL_PrecacheOther( "weapon_9mmm41a" );
}

const char *CSpForce::SoundName( Sound sound )
{
	static const char *const names[] = { "SpForce.Reload", "SpForce.M41A", "SpForce.GrenadeLaunch", "SpForce.Beretta" };
	return names[sound];
}

void CSpForce::Equip( void )
{
	const bool beretta = HasWeapon( SPFORCE_BERETTA );
	SetBodygroup( GROUP_GUN, beretta ? GUN_BERETTA : GUN_M41A );
	SetBodygroup( GROUP_HEAD, beretta ? HEAD_OF_BERETTA : HasWeapon( HGRUNT_GRENADELAUNCHER ) ? HEAD_OF_LAUNCHER : HEAD_MASK );
	m_cClipSize = m_cAmmoLoaded = beretta ? BERETTA_CLIP : GRUNT_CLIP_SIZE;
}

void CSpForce::Shoot( void )
{
	// with a Beretta the sequence of the rifle still asks for a burst
	if( HasWeapon( SPFORCE_BERETTA ))
		Shotgun();
	else
		FireShot( { 1, VECTOR_CONE_10DEGREES, 2048, BULLET_MONSTER_MP5, 4, (int)GetSkillValue( "plr_9mmM41A_bullet" ), m_iBrassShell, TE_BOUNCE_SHELL } );
}

// the grunt has a shotgun in the place of the pistol
void CSpForce::Shotgun( void )
{
	FireShot( { 1, VECTOR_CONE_6DEGREES, 2048, BULLET_MONSTER_9MM, 1, (int)GetSkillValue( "plr_beretta_bullet" ), m_iBrassShell, TE_BOUNCE_SHELL } );
}

int CSpForce::IRelationship( CBaseEntity *pTarget )
{
	if( FClassnameIs( pTarget->pev, "monster_human_grunt" ) && !m_iClass )
		return R_NO;
	return BaseClass::IRelationship( pTarget );
}

enum { GUN_OF_TERROR_GONE = 1 };	// the model has one rifle only

class CHTerror : public CHGrunt
{
	DECLARE_CLASS( CHTerror, CHGrunt );
public:
	// no helmet
	void TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType ) override
	{
		CSquadMonster::TraceAttack( pevAttacker, flDamage, vecDir, ptr, bitsDamageType );
	}

protected:
	const char *DefaultModel( void ) override { return "models/terror.mdl"; }
	float DefaultHealth( void ) override { return GetSkillValue( "terror_health" ); }
	float KickDamage( void ) override { return GetSkillValue( "terror_kick" ); }
	void Equip( void ) override { m_cClipSize = m_cAmmoLoaded = HasWeapon( HGRUNT_SHOTGUN ) ? 8 : GRUNT_CLIP_SIZE; }
	const char *ShootSequence( void ) override { return m_fStanding ? "standing_mp5" : "crouching_mp5"; }
	const char *SentenceGroup( int sentence ) override { return NULL; }	// the mod has no voice for them
	void DropGuns( bool gibbed ) override { HideGun(); }	// nothing to pick up
	bool HasGun( void ) override { return GetBodygroup( GROUP_GUN ) != GUN_OF_TERROR_GONE; }
	void HideGun( void ) override { SetBodygroup( GROUP_GUN, GUN_OF_TERROR_GONE ); }
};

LINK_ENTITY_TO_CLASS( monster_human_terror, CHTerror );

// both come down on a rope like the grunt
class CSpForceRepel : public CHGruntRepel
{
	DECLARE_CLASS( CSpForceRepel, CHGruntRepel );
public:
	char *TrooperName( void ) override { return "monster_human_spforce"; }
};

class CHTerrorRepel : public CHGruntRepel
{
	DECLARE_CLASS( CHTerrorRepel, CHGruntRepel );
public:
	char *TrooperName( void ) override { return "monster_human_terror"; }
};

LINK_ENTITY_TO_CLASS( monster_spforce_repel, CSpForceRepel );
LINK_ENTITY_TO_CLASS( monster_terror_repel, CHTerrorRepel );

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
// Allied specialists of Opposing Force: both carry a pistol, one a cutting torch, the other one medicine
#include "ally_grunt.h"
#include "beam.h"
#include "entity_sounds.h"
#include "game_features.h"
#include "scripted_sequence.h"
#include "skill_values.h"
#include "studio.h"
#include "visuals.h"
#include "entity_templates.h"
#include "ai_hybrid.h"
#include "player.h"
#include "pose_borrow.h"
#include "scrap_pile.h"
#include "turret_timer.h"

extern cvar_t ai_hybrid_debug;

constexpr float PISTOL_DISTANCE = 1024.0f;
constexpr int CLIP_EAGLE = 7, CLIP_HANDGUN = 17;

static const sound_script_default_t SOUND_EAGLE = { "NPC.DesertEagle", CHAN_WEAPON, { "weapons/desert_eagle_fire.wav" }, { 1.0f, 1.15f } };
static const sound_script_default_t SOUND_RELOAD_EAGLE = { "NPC.ReloadDesertEagle", CHAN_WEAPON, { "weapons/desert_eagle_reload.wav" } };
static const sound_script_default_t SOUND_HANDGUN = { "NPC.Handgun", CHAN_WEAPON, { "weapons/pl_gun3.wav" }, { 1.0f, 1.15f } };

class CAllySpecialist : public CAllyGrunt
{
	DECLARE_CLASS( CAllySpecialist, CAllyGrunt );
public:
	void Shoot( void ) override;
	void AIFireMoving( void ) override {}	// pistols only while standing

	DECLARE_DATADESC();

protected:
	enum { PISTOL_NONE, PISTOL_EAGLE, PISTOL_HANDGUN };

	const char *GunToDrop( void ) override { return m_iPistol == PISTOL_EAGLE ? "weapon_eagle" : "weapon_9mmhandgun"; }
	bool CanShootOnRope( void ) override { return false; }
	bool AISupport( void ) const override { return true; }	// ai_hybrid: medic and engineer stay back
	void TakePistol( int pistol, bool grenades );	// the weapons of the map have other numbers than those of the grunt

	int	m_iPistol;
};

BEGIN_DATADESC( CAllySpecialist )
	DEFINE_FIELD( m_iPistol, FIELD_INTEGER ),
END_DATADESC()

void CAllySpecialist::TakePistol( int pistol, bool grenades )
{
	RemoveAllWeapons();
	if( pistol != PISTOL_NONE )
		AddWeapon( HGRUNT_9MMAR );
	if( grenades )
		AddWeapon( HGRUNT_HANDGRENADE );
	m_iPistol = pistol;
	m_cClipSize = m_cAmmoLoaded = pistol == PISTOL_EAGLE ? CLIP_EAGLE : pistol == PISTOL_HANDGUN ? CLIP_HANDGUN : 0;
}

void CAllySpecialist::Shoot( void )
{
	if( m_iPistol == PISTOL_EAGLE )
		FireShot( { 1, VECTOR_CONE_2DEGREES, PISTOL_DISTANCE, BULLET_PLAYER_357, 4, (int)GetSkillValue( "357_bullet" ), 0, 0 } );
	else
		FireShot( { 1, VECTOR_CONE_2DEGREES, PISTOL_DISTANCE, BULLET_MONSTER_9MM, 4, 0, m_iBrassShell, TE_BOUNCE_SHELL } );
}

//=========================================================
// Torch - the flame is switched by the animations, the tank on the back explodes
//=========================================================
class CAllyTorch : public CAllySpecialist
{
	DECLARE_CLASS( CAllyTorch, CAllySpecialist );
public:
	void Activate( void ) override;
	void UpdateOnRemove( void ) override;
	void HandleAnimEvent( MonsterEvent_t *pEvent ) override;
	void PrescheduleThink( void ) override;
	void TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType ) override;
	void Killed( entvars_t *pevAttacker, int iGib ) override;
	void Precache( void ) override;
	void KeyValue( KeyValueData *pkvd ) override;
	void StartTask( Task_t *pTask ) override;
	void RunTask( Task_t *pTask ) override;
	void ScheduleChange( void ) override;
	Schedule_t *OrderSchedule( void ) override;
	bool CanBuildTurret( void ) override;
	bool BuildTurret( const Vector &spot ) override;
	bool IsBuilding( void ) const override;
	bool HasTurrets( void ) const override { return m_iTurrets > 0; }
	bool AutoTurret( void ) const override { return m_bAutoTurret; }
	void SetAutoTurret( bool on ) override;
	bool DismantleTurret( void ) override;

	DECLARE_DATADESC();
	CUSTOM_SCHEDULES;

protected:
	const char *DefaultModel( void ) override { return "models/hgrunt_torch.mdl"; }
	float DefaultHealth( void ) override { return GetSkillValue( "torch_ally_health" ); }
	float GrenadeSpeed( void ) override { return GetSkillValue( "torch_ally_gspeed" ); }
	float KickDamage( void ) override { return GetSkillValue( "torch_ally_kick" ); }
	void Equip( void ) override;
	void PrecacheGuns( void ) override;
	const char *SoundName( Sound sound ) override;
	const char *VoiceSound( int sound ) override;
	int VoicePitch( void ) override { return 95; }
	bool HasGun( void ) override { return pev->body == BODY_EAGLE && m_iPistol != PISTOL_NONE; }
	void HideGun( void ) override { pev->body = BODY_NOTHING; }

private:
	enum { BODY_EAGLE, BODY_TORCH, BODY_NOTHING };
	enum { WEAPON_OF_EAGLE = 1, WEAPON_OF_TORCH, WEAPON_OF_GRENADE };
	enum { AE_SHOW_GUN = 17, AE_SHOW_TORCH, AE_HIDE_TORCH, AE_FLAME_ON, AE_FLAME_OFF };

	void LightFlame( bool sparks );
	void UpdateFlame( void );
	void PutOutFlame( void );
	void ExplodeTank( void );
	void PlayNamed( const char *name );
	void PlaceTurret( void );
	void ForgetJob( void );

	int	m_iTurrets;		// key "turrets": how many it may build, 0: none
	int	m_iBuilt;
	float	m_flBuildTime = 8.0f;	// key "turrettime"
	float	m_flTurretLife = 180.0f;	// key "turretlife", 0: stays
	bool	m_bJob;
	bool	m_bCarrying;		// has the parts
	bool	m_bAutoTurret = true;	// key "turretauto", the player can switch it
	bool	m_bOwnJob;		// not asked for
	bool	m_bDismantle;		// the job takes m_hPile, the turret, down
	bool	m_bWorking;		// the torch is out
	int	m_iJobTries;
	Vector	m_vecBuild;
	EHANDLE	m_hPile;
	float	m_flNextOwnJob;

	EHANDLE	m_hFlame;	// don't save, is created again
	bool	m_bFlame;
	bool	m_bTankHit;
	Vector	m_vecTankHit;
};

LINK_ENTITY_TO_CLASS( monster_human_torch_ally, CAllyTorch );

BEGIN_DATADESC( CAllyTorch )
	DEFINE_FIELD( m_bFlame, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bTankHit, FIELD_BOOLEAN ),
	DEFINE_KEYFIELD( m_iTurrets, FIELD_INTEGER, "turrets" ),
	DEFINE_KEYFIELD( m_flBuildTime, FIELD_FLOAT, "turrettime" ),
	DEFINE_KEYFIELD( m_flTurretLife, FIELD_FLOAT, "turretlife" ),
	DEFINE_KEYFIELD( m_bAutoTurret, FIELD_BOOLEAN, "turretauto" ),
	DEFINE_FIELD( m_bOwnJob, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bDismantle, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_iBuilt, FIELD_INTEGER ),
	DEFINE_FIELD( m_bJob, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bCarrying, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bWorking, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_iJobTries, FIELD_INTEGER ),
	DEFINE_FIELD( m_vecBuild, FIELD_POSITION_VECTOR ),
	DEFINE_FIELD( m_hPile, FIELD_EHANDLE ),
	DEFINE_FIELD( m_flNextOwnJob, FIELD_TIME ),
END_DATADESC()

//=========================================================
// turrets from the parts of an item_scrap_pile
//=========================================================
#define TURRET_CLASS		"monster_sentry"
#define PILE_RANGE		1536.0f
#define TURRET_AUTOACTIVATE	32	// SF_MONSTER_TURRET_AUTOACTIVATE

enum
{
	TASK_TORCH_GO = LAST_GRUNT_TASK + 1,	// 0: to the parts, 1: to the place
	TASK_TORCH_TAKE,
	TASK_TORCH_SEQUENCE,			// 0: get the torch out, 1: put it away
	TASK_TORCH_WELD,
	TASK_TORCH_PLACE,
};

static Task_t tlTorchBuild[] =
{
	{ TASK_STOP_MOVING,		0.0f },
	{ TASK_TORCH_GO,		0.0f },
	{ TASK_WAIT_FOR_MOVEMENT,	0.0f },
	{ TASK_TORCH_TAKE,		0.0f },
	{ TASK_TORCH_GO,		1.0f },
	{ TASK_WAIT_FOR_MOVEMENT,	0.0f },
	{ TASK_TORCH_SEQUENCE,		0.0f },
	{ TASK_TORCH_WELD,		0.0f },
	{ TASK_TORCH_SEQUENCE,		1.0f },
	{ TASK_TORCH_PLACE,		0.0f },
};

static Schedule_t slTorchBuild[] =
{
	{
		tlTorchBuild,
		ARRAYSIZE( tlTorchBuild ),
		bits_COND_HEAVY_DAMAGE|bits_COND_HEAR_SOUND,
		bits_SOUND_DANGER,
		"TorchBuild"
	},
};

DEFINE_CUSTOM_SCHEDULES( CAllyTorch )
{
	slTorchBuild,
};

IMPLEMENT_CUSTOM_SCHEDULES( CAllyTorch, CAllySpecialist );

void CAllyTorch::KeyValue( KeyValueData *pkvd )
{
	if( FStrEq( pkvd->szKeyName, "turrets" ))
	{
		m_iTurrets = atoi( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if( FStrEq( pkvd->szKeyName, "turrettime" ))
	{
		m_flBuildTime = atof( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if( FStrEq( pkvd->szKeyName, "turretlife" ))
	{
		m_flTurretLife = atof( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if( FStrEq( pkvd->szKeyName, "turretauto" ))
	{
		m_bAutoTurret = atoi( pkvd->szValue ) != 0;
		pkvd->fHandled = TRUE;
	}
	else BaseClass::KeyValue( pkvd );
}

void CAllyTorch::Precache( void )
{
	BaseClass::Precache();
	if( m_iTurrets > 0 )
		UTIL_PrecacheOther( TURRET_CLASS );
}

bool CAllyTorch::IsBuilding( void ) const
{
	return m_pSchedule == slTorchBuild;
}

bool CAllyTorch::CanBuildTurret( void )
{
	return !m_bJob && IsAlive() && !IsDown() && !m_pCine && m_iBuilt < m_iTurrets && TurretTimer_Left( this ).empty()
		&& ( m_bCarrying || CScrapPile::Nearest( GetAbsOrigin(), PILE_RANGE ));
}

bool CAllyTorch::BuildTurret( const Vector &spot )
{
	if( !CanBuildTurret( ))
		return false;

	// down to the floor, and enough room for the gun
	TraceResult tr;
	UTIL_TraceLine( spot + Vector( 0, 0, 36 ), spot - Vector( 0, 0, 128 ), ignore_monsters, edict(), &tr );
	if( tr.fStartSolid || tr.flFraction == 1.0f )
		return false;
	m_vecBuild = tr.vecEndPos;

	CScrapPile *pile = CScrapPile::Nearest( GetAbsOrigin(), PILE_RANGE );
	m_hPile = pile;
	m_bJob = true;
	m_bOwnJob = false;
	m_bDismantle = false;
	m_iJobTries = 0;
	if( m_MonsterState == MONSTERSTATE_IDLE || m_MonsterState == MONSTERSTATE_ALERT )
	{
		RouteClear();
		ClearSchedule();
	}
	ALERT( at_aiconsole, "engineer %i: builds a turret at %.0f %.0f %.0f\n", entindex(), m_vecBuild.x, m_vecBuild.y, m_vecBuild.z );
	return true;
}

void CAllyTorch::SetAutoTurret( bool on )
{
	m_bAutoTurret = on;
	// what it has started on its own is dropped as well
	if( !on && m_bJob && m_bOwnJob )
	{
		ForgetJob();
		if( IsBuilding( ))
			ClearSchedule();
	}
}

bool CAllyTorch::DismantleTurret( void )
{
	CBaseEntity *turret = TurretTimer_Find( this );
	if( m_bJob || !turret || !IsAlive() || IsDown() || m_pCine )
		return false;
	m_vecBuild = turret->GetAbsOrigin();
	m_hPile = NULL;
	m_bJob = m_bDismantle = true;
	m_bOwnJob = false;
	m_iJobTries = 0;
	if( m_MonsterState == MONSTERSTATE_IDLE || m_MonsterState == MONSTERSTATE_ALERT )
	{
		RouteClear();
		ClearSchedule();
	}
	return true;
}

void CAllyTorch::ForgetJob( void )
{
	m_bJob = false;
	m_flNextOwnJob = gpGlobals->time + 45.0f;
}

Schedule_t *CAllyTorch::OrderSchedule( void )
{
	// now and then on its own: in a fight, with parts near, a bit towards the enemy
	if( !m_bJob && m_MonsterState == MONSTERSTATE_COMBAT && m_hEnemy != NULL && gpGlobals->time > m_flNextOwnJob && m_bAutoTurret && m_iTurrets > 0 )
	{
		Vector toEnemy = m_hEnemy->GetAbsOrigin() - GetAbsOrigin();
		toEnemy.z = 0.0f;
		m_flNextOwnJob = gpGlobals->time + 10.0f;
		if( toEnemy.Length() > 200.0f && BuildTurret( GetAbsOrigin() + toEnemy.Normalize() * 64.0f ))
			m_bOwnJob = true;
	}

	if( m_bJob && !IsDown() && !m_pCine && !HasConditions( bits_COND_HEAVY_DAMAGE ))
	{
		if( ++m_iJobTries <= 4 )
			return slTorchBuild;
		ForgetJob();
	}
	return BaseClass::OrderSchedule();
}

void CAllyTorch::ScheduleChange( void )
{
	if( m_pSchedule == slTorchBuild && !HasConditions( bits_COND_TASK_FAILED ) && m_iJobTries > 0 )
		--m_iJobTries;	// a hit or a danger broke it off: only failures count
	// broken off with the torch in the hand
	if( m_bWorking )
	{
		m_bWorking = false;
		PutOutFlame();
		pev->body = m_iPistol != PISTOL_NONE ? BODY_EAGLE : BODY_TORCH;
	}
	BaseClass::ScheduleChange();
}

void CAllyTorch::PlayNamed( const char *name )
{
	const int sequence = LookupSequence( name );
	if( sequence < 0 )
		return;
	// nothing else may choose an animation meanwhile
	m_Activity = m_IdealActivity = ACT_SPECIAL_ATTACK1;
	pev->sequence = sequence;
	pev->frame = 0;
	ResetSequenceInfo();
}

void CAllyTorch::StartTask( Task_t *pTask )
{
	switch( pTask->iTask )
	{
	case TASK_TORCH_GO:
	{
		const bool toPile = pTask->flData == 0.0f;
		if( toPile && ( m_bCarrying || m_hPile == NULL ))
		{
			TaskComplete();
			break;
		}
		Vector goal = toPile ? m_hPile->GetAbsOrigin() : m_vecBuild;
		Vector back = GetAbsOrigin() - goal;
		back.z = 0.0f;
		if( back.Length() <= 56.0f )
		{
			TaskComplete();
			break;
		}
		// beside it, not on it
		goal = goal + back.Normalize() * 40.0f;
		if( MoveToLocation( ACT_RUN, 2.0f, goal ))
			TaskComplete();
		else TaskFail();
		break;
	}
	case TASK_TORCH_TAKE:
	{
		if( !m_bCarrying && !m_bDismantle )
		{
			CScrapPile *pile = static_cast<CScrapPile *>( (CBaseEntity *)m_hPile );
			if( !pile || ( pile->GetAbsOrigin() - GetAbsOrigin( )).Length2D() > 96.0f || !pile->TakePart( ))
			{
				ForgetJob();
				TaskFail();
				break;
			}
			m_bCarrying = true;
		}
		TaskComplete();
		break;
	}
	case TASK_TORCH_SEQUENCE:
		m_bWorking = true;
		MakeIdealYaw( m_vecBuild );
		SetYawSpeed();
		if( pTask->flData == 0.0f )
			PlayNamed( m_iPistol != PISTOL_NONE ? "pull_torch_wgun" : "pull_torch_nogun" );
		else PlayNamed( "store_torch" );
		break;
	case TASK_TORCH_WELD:
		PlayNamed( m_iPistol != PISTOL_NONE ? "cut_door_wgun" : "cut_door_nogun" );
		// taking down is quicker than building
		m_flWaitFinished = gpGlobals->time + m_flBuildTime * ( m_bDismantle ? 0.5f : 1.0f );
		break;
	case TASK_TORCH_PLACE:
		PlaceTurret();
		TaskComplete();
		break;
	default:
		BaseClass::StartTask( pTask );
		break;
	}
}

void CAllyTorch::RunTask( Task_t *pTask )
{
	switch( pTask->iTask )
	{
	case TASK_TORCH_SEQUENCE:
		MakeIdealYaw( m_vecBuild );
		ChangeYaw( pev->yaw_speed );
		if( m_fSequenceFinished )
			TaskComplete();
		break;
	case TASK_TORCH_WELD:
		if( gpGlobals->time >= m_flWaitFinished )
			TaskComplete();
		break;
	default:
		BaseClass::RunTask( pTask );
		break;
	}
}

void CAllyTorch::PlaceTurret( void )
{
	m_bWorking = false;
	PutOutFlame();
	if( m_bDismantle )
	{
		// gone meanwhile: nothing to take along
		if( CBaseEntity *turret = TurretTimer_Find( this ))
		{
			UTIL_Remove( turret );
			m_bCarrying = true;
			m_iBuilt--;
		}
		ForgetJob();
		m_bDismantle = false;
		return;
	}
	m_bCarrying = false;
	m_iBuilt++;
	ForgetJob();

	CBaseEntity *entity = CreateEntityByName( TURRET_CLASS );
	CBaseMonster *turret = entity ? entity->MyMonsterPointer() : NULL;
	if( !turret )
		return;
	turret->SetAbsOrigin( m_vecBuild );
	turret->SetAbsAngles( Vector( 0, GetAbsAngles().y, 0 ));
	SetBits( turret->pev->spawnflags, TURRET_AUTOACTIVATE );
	turret->m_iClass = CLASS_PLAYER_ALLY;
	EntityTemplates_Inherit( turret, this );
	DispatchSpawn( turret->edict( ));
	TurretTimer_Start( turret, m_flTurretLife, this );
}

static const visual_default_t VISUAL_FLAME = visual_default_t( "TorchGrunt.Beam" ).Model( "sprites/xbeam3.spr" ).Color( 0, 0, 255 ).Alpha( 255 )
	.Beam( 5, 0, 20 ).BeamFlags( BEAM_FSHADEIN );
static const visual_default_t VISUAL_FLAME_LIGHT = visual_default_t( "TorchGrunt.DynLight" ).Color( 251, 68, 36 ).Life( 0.15f ).Radius( { 40, 120 } );

void CAllyTorch::PrecacheGuns( void )
{
	PrecacheSoundScript( SoundName( SOUND_OF_BURST ), SOUND_EAGLE );
	PrecacheSoundScript( SoundName( SOUND_OF_RELOAD ), SOUND_RELOAD_EAGLE );
	PRECACHE_SOUND( "fgrunt/torch_light.wav" );	// of the model
	PRECACHE_SOUND( "fgrunt/torch_cut_loop.wav" );
	PrecacheVisual( VISUAL_FLAME );
	PrecacheVisual( VISUAL_FLAME_LIGHT );
}

const char *CAllyTorch::SoundName( Sound sound )
{
	return sound == SOUND_OF_RELOAD ? "TorchGrunt.ReloadDesertEagle" : "TorchGrunt.DesertEagle";
}

const char *CAllyTorch::VoiceSound( int sound )
{
	static const char *const names[] = { "TorchGrunt.Pain", "TorchGrunt.Die", "TorchGrunt.CallMedic" };
	return names[sound];
}

void CAllyTorch::Equip( void )
{
	const bool eagle = !m_bHaveWeapons || HasWeapon( WEAPON_OF_EAGLE );
	const bool torch = HasWeapon( WEAPON_OF_TORCH ), grenades = m_bHaveWeapons && HasWeapon( WEAPON_OF_GRENADE );
	TakePistol( eagle ? PISTOL_EAGLE : PISTOL_NONE, grenades );
	pev->body = eagle ? BODY_EAGLE : torch ? BODY_TORCH : BODY_NOTHING;
}

void CAllyTorch::HandleAnimEvent( MonsterEvent_t *pEvent )
{
	switch( pEvent->event )
	{
	case AE_SHOW_GUN:
		pev->body = m_iPistol != PISTOL_NONE ? BODY_EAGLE : BODY_TORCH;
		break;
	case AE_SHOW_TORCH:
		pev->body = BODY_TORCH;
		break;
	case AE_HIDE_TORCH:
		pev->body = BODY_NOTHING;
		break;
	case AE_FLAME_ON:
		LightFlame( true );
		break;
	case AE_FLAME_OFF:
		PutOutFlame();
		break;
	default:
		BaseClass::HandleAnimEvent( pEvent );
		break;
	}
}

void CAllyTorch::LightFlame( bool sparks )
{
	enum { ATTACHMENT_TIP = 3, ATTACHMENT_NOZZLE = 4 };	// numbers of the client start at 1

	PutOutFlame();
	m_bFlame = true;
	CBeam *beam = CreateBeamFromVisual( GetVisual( VISUAL_FLAME ));
	if( !beam )
		return;
	beam->EntsInit( entindex(), entindex( ));
	beam->SetStartAttachment( ATTACHMENT_NOZZLE );
	beam->SetEndAttachment( ATTACHMENT_TIP );
	SetBits( beam->pev->spawnflags, SF_BEAM_TEMPORARY );
	m_hFlame = beam;
	if( sparks )
	{
		Vector position, angles;
		GetAttachment( ATTACHMENT_TIP - 1, position, angles );
		UTIL_Sparks( position );
	}
}

void CAllyTorch::PutOutFlame( void )
{
	m_bFlame = false;
	if( m_hFlame != NULL )
		UTIL_Remove( m_hFlame );
	m_hFlame = NULL;
}

void CAllyTorch::UpdateFlame( void )
{
	extern void StreakSplash( const Vector &origin, const Vector &direction, int color, int count, int speed, int velocityRange );
	constexpr float REACH = 5.0f;
	constexpr int SPARK_COLOR = 10;

	if( m_hFlame == NULL )
		return;

	Vector start, end, angles;
	GetAttachment( 2, start, angles );
	GetAttachment( 3, end, angles );

	TraceResult tr;
	UTIL_TraceLine( start, start + ( end - start ).Normalize() * REACH, ignore_monsters, edict(), &tr );
	if( tr.flFraction != 1.0f )
	{
		UTIL_Sparks( tr.vecEndPos );
		UTIL_DecalTrace( &tr, "{shot1" );
		StreakSplash( tr.vecEndPos, tr.vecPlaneNormal, SPARK_COLOR, 30, 25, 50 );
	}
	if( const visual_t *visual = GetVisual( VISUAL_FLAME ))
	{
		const float brightness = Visual_Pick( visual->alpha );
		m_hFlame->pev->renderamt = RANDOM_FLOAT( brightness * 0.75f, brightness );
	}
	SendVisualLight( end, GetVisual( VISUAL_FLAME_LIGHT ));
}

void CAllyTorch::Activate( void )
{
	BaseClass::Activate();
	if( m_bFlame && m_hFlame == NULL )
		LightFlame( false );
}

void CAllyTorch::UpdateOnRemove( void )
{
	PutOutFlame();
	BaseClass::UpdateOnRemove();
}

void CAllyTorch::PrescheduleThink( void )
{
	if( m_bFlame )
		UpdateFlame();
	BaseClass::PrescheduleThink();
}

void CAllyTorch::TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType )
{
	// rules of a template replace what the monster does on its own
	if( EntityTemplates_ReplacesTraceAttack( this ))
	{
		CBaseMonster::TraceAttack( pevAttacker, flDamage, vecDir, ptr, bitsDamageType );
		return;
	}

	constexpr int HITGROUP_TANK = 8;
	if( ptr->iHitgroup == HITGROUP_TANK && FBitSet( bitsDamageType, DMG_BULLET|DMG_SLASH|DMG_BLAST|DMG_CLUB ) && IsAlive( ))
	{
		// Explodes when the damage arrives. Other shots of the same salvo are still being collected.
		UTIL_Ricochet( ptr->vecEndPos, 1.0f );
		m_bTankHit = true;
		m_vecTankHit = ptr->vecEndPos;
		flDamage = pev->health + 1.0f;
		bitsDamageType = ( bitsDamageType & ~DMG_NEVERGIB )|DMG_BLAST|DMG_ALWAYSGIB;
	}
	BaseClass::TraceAttack( pevAttacker, flDamage, vecDir, ptr, bitsDamageType );
}

void CAllyTorch::Killed( entvars_t *pevAttacker, int iGib )
{
	PutOutFlame();
	if( m_bTankHit )
	{
		m_bTankHit = false;
		iGib = GIB_ALWAYS;
		ExplodeTank();
	}
	BaseClass::Killed( pevAttacker, iGib );
}

void CAllyTorch::ExplodeTank( void )
{
	constexpr float RADIUS = 125.0f, MAX_DAMAGE = 75.0f;

	MESSAGE_BEGIN( MSG_PAS, SVC_TEMPENTITY, m_vecTankHit );
		WRITE_BYTE( TE_EXPLOSION );
		WRITE_COORD( m_vecTankHit.x );
		WRITE_COORD( m_vecTankHit.y );
		WRITE_COORD( m_vecTankHit.z );
		WRITE_SHORT( g_sModelIndexFireball );
		WRITE_BYTE( 15 );	// scale * 10
		WRITE_BYTE( 15 );	// framerate
		WRITE_BYTE( TE_EXPLFLAG_NONE );
	MESSAGE_END();
	Create( "spark_shower", m_vecTankHit, Vector( 0.0f, 0.0f, 1.0f ));

	pev->takedamage = DAMAGE_NO;	// it is dead already
	::RadiusDamage( GetAbsOrigin(), pev, pev, Q_min( pev->max_health, MAX_DAMAGE ), RADIUS, CLASS_NONE, DMG_BLAST );
}

//=========================================================
// Medic - heals the player it follows and wounded friends who call it
//=========================================================
class CAllyMedic : public CAllySpecialist
{
	DECLARE_CLASS( CAllyMedic, CAllySpecialist );
public:
	void Precache( void ) override;
	void HandleAnimEvent( MonsterEvent_t *pEvent ) override;
	void StartTask( Task_t *pTask ) override;
	void RunTask( Task_t *pTask ) override;
	void ScheduleChange( void ) override;
	void SetAnswerQuestion( CTalkMonster *pSpeaker ) override;
	void AIDuty( void ) override;
	int RevivesLeft( void ) const override;
	float NativeResource( void ) override { return Q_max( m_flMedicine, 0.0f ); }
	void SpendNativeResource( float amount ) override { m_flMedicine -= amount; }
	bool ReadyToHeal( void ) override;
	void StartHealing( CBaseEntity *pPatient ) override;

	CUSTOM_SCHEDULES;
	DECLARE_DATADESC();

protected:
	const char *DefaultModel( void ) override { return "models/hgrunt_medic.mdl"; }
	float DefaultHealth( void ) override { return GetSkillValue( "medic_ally_health" ); }
	float GrenadeSpeed( void ) override { return GetSkillValue( "medic_ally_gspeed" ); }
	float KickDamage( void ) override { return GetSkillValue( "medic_ally_kick" ); }
	void Equip( void ) override;
	void PrecacheGuns( void ) override;
	const char *SoundName( Sound sound ) override;
	const char *VoiceSound( int sound ) override;
	int VoicePitch( void ) override { return m_iHead == HEAD_BLACK ? 100 : 105; }
	bool HasGun( void ) override { return GetBodygroup( GunGroup( )) == GUN_EAGLE || GetBodygroup( GunGroup( )) == GUN_HANDGUN; }
	void HideGun( void ) override { ShowInHand( GUN_NOTHING ); }
	void DropGuns( bool gibbed ) override;
	Schedule_t *PeacefulSchedule( void ) override;

private:
	enum { HEAD_WHITE, HEAD_BLACK };
	enum { GUN_EAGLE, GUN_HANDGUN, GUN_NEEDLE, GUN_NOTHING };
	enum { WEAPON_OF_EAGLE = 1, WEAPON_OF_HANDGUN, WEAPON_OF_NEEDLE, WEAPON_OF_GRENADE };
	enum { AE_HIDE_GUN = 15, AE_SHOW_NEEDLE, AE_HIDE_NEEDLE, AE_SHOW_GUN };

	int GunGroup( void );	// the last one, the head is before it
	void ShowInHand( int gun ) { SetBodygroup( GunGroup(), gun ); }
	void ShowGun( void ) { ShowInHand( m_iPistol == PISTOL_EAGLE ? GUN_EAGLE : m_iPistol == PISTOL_HANDGUN ? GUN_HANDGUN : GUN_NEEDLE ); }

	bool CanTreat( CBaseEntity *patient );
	bool GiveMedicine( void );
	void EndHealing( void );

	float	m_flMedicine;		// health that is left
	float	m_flNextHealing;
	EHANDLE	m_hLeader;		// the player it follows, while it heals somebody else
	bool	m_bHealing;		// in its schedule
	bool	m_bSaidEmpty;
	float	m_flNextTreatment;	// ai_team_medic
	EHANDLE	m_hRevive;		// ai_team_revive: the fallen one it looks after
	int	m_iRevives;		// how often it has done that
	string_t	m_iszReviveMap;		// on this map, a new one starts anew
	bool	m_bReviveWalking;	// the direct way was tried last
	bool	ReviveDuty( void );
	bool	SeesFallen( CBaseEntity *fallen );
};

LINK_ENTITY_TO_CLASS( monster_human_medic_ally, CAllyMedic );

BEGIN_DATADESC( CAllyMedic )
	DEFINE_FIELD( m_flMedicine, FIELD_FLOAT ),
	DEFINE_FIELD( m_flNextHealing, FIELD_TIME ),
	DEFINE_FIELD( m_hLeader, FIELD_EHANDLE ),
	DEFINE_FIELD( m_bHealing, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bSaidEmpty, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_flNextTreatment, FIELD_TIME ),
	DEFINE_FIELD( m_hRevive, FIELD_EHANDLE ),
	DEFINE_FIELD( m_iRevives, FIELD_INTEGER ),
	DEFINE_FIELD( m_iszReviveMap, FIELD_STRING ),
	DEFINE_FIELD( m_bReviveWalking, FIELD_BOOLEAN ),
END_DATADESC()

static const sound_script_default_t SOUND_HEAL = { "MedicGrunt.Heal", CHAN_WEAPON, { "fgrunt/medic_give_shot.wav" } };

enum
{
	TASK_MEDIC_ANNOUNCE = LAST_GRUNT_TASK + 1,
	TASK_MEDIC_HEAL,
	TASK_MEDIC_REVIVE,
};

static Task_t tlMedicHeal[] =
{
	{ TASK_MOVE_TO_TARGET_RANGE,		50.0f },
	{ TASK_FACE_TARGET,			0.0f },
	{ TASK_MEDIC_ANNOUNCE,			0.0f },
	{ TASK_PLAY_SEQUENCE_FACE_TARGET,	(float)ACT_ARM },
	{ TASK_MEDIC_HEAL,			100.0f },	// reach
	{ TASK_PLAY_SEQUENCE_FACE_TARGET,	(float)ACT_DISARM },
};

static Schedule_t slMedicHeal[] =
{
	{
		tlMedicHeal,
		ARRAYSIZE( tlMedicHeal ),
		bits_COND_LIGHT_DAMAGE|bits_COND_HEAVY_DAMAGE|bits_COND_HEAR_SOUND|bits_COND_NEW_ENEMY,
		bits_SOUND_DANGER,
		"MedicHeal"
	},
};

static Task_t tlMedicRevive[] =
{
	{ TASK_MOVE_TO_TARGET_RANGE,		50.0f },
	{ TASK_FACE_TARGET,			0.0f },
	{ TASK_MEDIC_ANNOUNCE,			0.0f },
	{ TASK_MEDIC_REVIVE,			0.0f },
};

// nothing interrupts it, a life depends on it
static Schedule_t slMedicRevive[] =
{
	{
		tlMedicRevive,
		ARRAYSIZE( tlMedicRevive ),
		0,
		0,
		"MedicRevive"
	},
};

DEFINE_CUSTOM_SCHEDULES( CAllyMedic )
{
	slMedicHeal,
	slMedicRevive,
};

IMPLEMENT_CUSTOM_SCHEDULES( CAllyMedic, CAllySpecialist );

void CAllyMedic::Precache( void )
{
	BaseClass::Precache();
	PRECACHE_SOUND( "fgrunt/medical.wav" );
	PRECACHE_MODEL( BORROW_GETUP_MODEL );	// soldiers without "get_up" borrow it
}

void CAllyMedic::PrecacheGuns( void )
{
	PrecacheSoundScript( "MedicGrunt.DesertEagle", SOUND_EAGLE );
	PrecacheSoundScript( "MedicGrunt.ReloadDesertEagle", SOUND_RELOAD_EAGLE );
	PrecacheSoundScript( "MedicGrunt.Handgun", SOUND_HANDGUN );
	PrecacheSoundScript( "MedicGrunt.Reload", SOUND_NPC_RELOAD );
	PrecacheSoundScript( SOUND_HEAL );
}

const char *CAllyMedic::SoundName( Sound sound )
{
	if( sound == SOUND_OF_RELOAD )
		return m_iPistol == PISTOL_EAGLE ? "MedicGrunt.ReloadDesertEagle" : "MedicGrunt.Reload";
	return m_iPistol == PISTOL_EAGLE ? "MedicGrunt.DesertEagle" : "MedicGrunt.Handgun";
}

const char *CAllyMedic::VoiceSound( int sound )
{
	static const char *const names[] = { "MedicGrunt.Pain", "MedicGrunt.Die", "MedicGrunt.CallMedic" };
	return names[sound];
}

int CAllyMedic::GunGroup( void )
{
	const studiohdr_t *header = (const studiohdr_t *)GET_MODEL_PTR( edict( ));
	return header ? Q_max( header->numbodyparts - 1, 0 ) : 0;
}

void CAllyMedic::Equip( void )
{
	const bool needleOnly = m_bHaveWeapons && !HasWeapon( WEAPON_OF_EAGLE ) && !HasWeapon( WEAPON_OF_HANDGUN );
	const bool eagle = !m_bHaveWeapons || HasWeapon( WEAPON_OF_EAGLE );
	TakePistol( eagle ? PISTOL_EAGLE : needleOnly ? PISTOL_NONE : PISTOL_HANDGUN, m_bHaveWeapons && HasWeapon( WEAPON_OF_GRENADE ));

	if( m_iHead < HEAD_WHITE || m_iHead > HEAD_BLACK )
		m_iHead = RANDOM_LONG( HEAD_WHITE, HEAD_BLACK );
	ShowGun();
	SetBodygroup( GunGroup() - 1, m_iHead );
	m_voicePitch = VoicePitch();
	m_flMedicine = GetSkillValue( "medic_ally_heal" );
}

void CAllyMedic::DropGuns( bool gibbed )
{
	const bool armed = HasGun() && !FBitSet( pev->spawnflags, SF_MONSTER_NO_WPN_DROP );
	BaseClass::DropGuns( gibbed );
	if( armed && g_features.medic_drop_healthkit && m_flMedicine >= GetSkillValue( "healthkit" ) )
	{
		m_flMedicine = 0.0f;
		DropItem( (char *)"item_healthkit", BodyTarget( GetAbsOrigin( )), GetAbsAngles( ));
	}
}

void CAllyMedic::HandleAnimEvent( MonsterEvent_t *pEvent )
{
	switch( pEvent->event )
	{
	case AE_HIDE_GUN:
	case AE_HIDE_NEEDLE:
		ShowInHand( GUN_NOTHING );
		break;
	case AE_SHOW_NEEDLE:
		ShowInHand( GUN_NEEDLE );
		break;
	case AE_SHOW_GUN:
		ShowGun();
		break;
	default:
		BaseClass::HandleAnimEvent( pEvent );
		break;
	}
}

//=========================================================
// healing
//=========================================================
bool CAllyMedic::ReadyToHeal( void )
{
	return IsAlive() && pev->deadflag == DEAD_NO && m_flMedicine > 0.0f && !m_bHealing && gpGlobals->time >= m_flNextHealing
		&& m_hEnemy == NULL && !m_pCine && ( m_MonsterState == MONSTERSTATE_IDLE || m_MonsterState == MONSTERSTATE_ALERT )
		&& ( m_hTargetEnt == NULL || m_hTargetEnt->IsPlayer( ));
}

void CAllyMedic::StartHealing( CBaseEntity *pPatient )
{
	if( IsFollowing( ))
		m_hLeader = m_hTargetEnt;
	m_bVisiting = !IsFollowing() && pPatient->IsPlayer();
	m_hTargetEnt = pPatient;
	ClearConditions( bits_COND_CLIENT_PUSH );
	ClearSchedule();
}

bool CAllyMedic::CanTreat( CBaseEntity *patient )
{
	return patient && patient->IsAlive() && patient->pev->deadflag == DEAD_NO && patient->pev->health < patient->pev->max_health && IRelationship( patient ) <= R_NO;
}

Schedule_t *CAllyMedic::PeacefulSchedule( void )
{
	// ai_team_medic: every scratch, from further away
	const bool team = AI_Setting( AI_EXT_MEDIC ) != 0;
	const float NOTICES_WOUNDS = team ? 768.0f : 128.0f, WOUNDED = team ? 0.99f : 0.75f;
	if( m_hTargetEnt == NULL || m_pCine || !CanTreat( m_hTargetEnt ))
	{
		if( m_hTargetEnt != NULL && !m_hTargetEnt->IsPlayer( ))
			EndHealing();
		return NULL;
	}

	if( m_hTargetEnt->IsPlayer( ))
	{
		if( gpGlobals->time < m_flNextHealing || TargetDistance() > NOTICES_WOUNDS || m_hTargetEnt->pev->health > m_hTargetEnt->pev->max_health * WOUNDED )
			return NULL;
		if( m_flMedicine <= 0.0f )
		{
			if( !m_bSaidEmpty && !IsTalking( ))
			{
				m_bSaidEmpty = true;
				m_hTalkTarget = m_hTargetEnt;
				PlaySentence( "MG_NOTHEAL", 2.0f, VOL_NORM, ATTN_IDLE );
			}
			return NULL;
		}
	}
	m_bHealing = true;
	return slMedicHeal;
}

// is called when a schedule is over, for whatever reason
void CAllyMedic::ScheduleChange( void )
{
	if( m_bHealing )
		EndHealing();
	BaseClass::ScheduleChange();
}

void CAllyMedic::EndHealing( void )
{
	constexpr float PAUSE = 3.0f;	// also if the patient could not be reached

	m_bHealing = false;
	m_flNextHealing = gpGlobals->time + PAUSE;
	if( m_hTargetEnt == NULL || !m_hTargetEnt->IsPlayer() || m_bVisiting )
	{
		m_bVisiting = false;
		m_hTargetEnt = m_hLeader != NULL && m_hLeader->IsAlive() ? (CBaseEntity *)m_hLeader : NULL;
		if( m_movementGoal == MOVEGOAL_TARGETENT )
			RouteClear();
	}
	m_hLeader = NULL;
	if( IsAlive() && !HasGun( ))
		ShowGun();
}

// not FVisible: whoever is down has "notarget", so no enemy sees him
bool CAllyMedic::SeesFallen( CBaseEntity *fallen )
{
	TraceResult tr;
	UTIL_TraceLine( EyePosition(), fallen->GetAbsOrigin() + Vector( 0, 0, 12 ), ignore_monsters, ignore_glass, edict(), &tr );
	return tr.flFraction == 1.0f;
}

int CAllyMedic::RevivesLeft( void ) const
{
	const bool here = !FStringNull( m_iszReviveMap ) && FStrEq( STRING( m_iszReviveMap ), STRING( gpGlobals->mapname ));
	return Q_max( AI_Setting( AI_EXT_REVIVE ) - ( here ? m_iRevives : 0 ), 0 );
}

// ai_team_revive: a fallen teammate comes before everything else. True while
// the medic is busy with one.
bool CAllyMedic::ReviveDuty( void )
{
	CBaseMonster *monster = m_hRevive != NULL ? m_hRevive->MyMonsterPointer() : NULL;
	CTalkMonster *patient = monster ? monster->MyTalkMonsterPointer() : NULL;

	if( patient && patient->IsDown( ))
	{
		if( m_pSchedule == slMedicRevive )
			return true;

		// on the trail of the player until the fallen one is in sight
		if( m_pSchedule == GetScheduleOfType( SCHED_TLK_FOLLOW_TRAIL ))
		{
			if(( patient->GetAbsOrigin() - GetAbsOrigin( )).Length() > 320.0f || !SeesFallen( patient ) || !Duck( false ))
				return true;
			m_hTargetEnt = patient;
			m_bReviveWalking = false;
			ChangeSchedule( slMedicRevive );
			return true;
		}

		// no way there: go where the player went
		CBaseEntity *player = UTIL_PlayerByIndex( 1 );
		if( !m_bReviveWalking && player && AI_Setting( AI_EXT_TRAIL ) && !SeesFallen( patient ))
		{
			m_bReviveWalking = true;
			m_hTargetEnt = player;
			if( StartTrail( static_cast<CBasePlayer *>( player )))
				return true;
		}
	}

	if( m_hRevive != NULL )
	{
		// done or given up
		m_hRevive = NULL;
		m_hTargetEnt = m_hLeader != NULL && m_hLeader->IsAlive() ? (CBaseEntity *)m_hLeader : NULL;
		m_hLeader = NULL;
		if( !HasGun( ))
			ShowGun();
	}

	if( RevivesLeft() <= 0 )
		return false;

	patient = NULL;
	float best = 4096.0f;
	CBaseEntity *other = NULL;
	while(( other = UTIL_FindEntityInSphere( other, GetAbsOrigin(), 4096.0f )) != NULL )
	{
		CBaseMonster *neighbour = other->MyMonsterPointer();
		CTalkMonster *talk = neighbour ? neighbour->MyTalkMonsterPointer() : NULL;
		const float distance = ( other->GetAbsOrigin() - GetAbsOrigin( )).Length();
		if( talk && talk->IsDown() && distance < best )
		{
			patient = talk;
			best = distance;
		}
	}
	if( !patient )
		return false;

	// badly hurt and under fire it keeps its head down, as long as there is time
	if( pev->health < pev->max_health * 0.4f && m_hEnemy != NULL && HasConditions( bits_COND_SEE_ENEMY )
		&& patient->DownTimeLeft() > 20.0f )
		return false;

	if( m_bHealing )
		EndHealing();
	if( IsFollowing( ))
		m_hLeader = m_hTargetEnt;
	m_hRevive = patient;
	m_hTargetEnt = patient;
	m_bReviveWalking = false;
	ChangeSchedule( slMedicRevive );
	return true;
}

// ai_team_medic: never runs out, treats itself and whoever of the team is hurt
void CAllyMedic::AIDuty( void )
{
	BaseClass::AIDuty();

	if( ReviveDuty( ))
		return;

	if( !AI_Setting( AI_EXT_MEDIC ))
		return;
	m_flMedicine = GetSkillValue( "medic_ally_heal" );

	if( gpGlobals->time < m_flNextTreatment )
		return;
	m_flNextTreatment = gpGlobals->time + 1.0f;
	if( m_hEnemy != NULL && m_hEnemy->IsAlive( ))
		return;

	if( pev->health < pev->max_health )
	{
		TakeHealth( 10.0f, DMG_GENERIC );
		EmitSoundScript( SOUND_HEAL.name );
	}

	if( !ReadyToHeal( ))
		return;

	CBaseEntity *patient = NULL;
	float worst = 1.0f;
	CBaseEntity *other = NULL;
	while(( other = UTIL_FindEntityInSphere( other, GetAbsOrigin(), 768.0f )) != NULL )
	{
		if( other == this || !CanTreat( other ))
			continue;
		if( !other->IsPlayer( ))
		{
			CBaseMonster *monster = other->MyMonsterPointer();
			CTalkMonster *talk = monster ? monster->MyTalkMonsterPointer() : NULL;
			if( !talk || !talk->IsTeammate( ))
				continue;
		}
		const float health = other->pev->health / other->pev->max_health;
		if( health < worst && FVisible( other ))
		{
			patient = other;
			worst = health;
		}
	}
	if( patient )
		StartHealing( patient );
}

void CAllyMedic::SetAnswerQuestion( CTalkMonster *pSpeaker )
{
	if( !m_bHealing )
		BaseClass::SetAnswerQuestion( pSpeaker );
}

bool CAllyMedic::GiveMedicine( void )
{
	constexpr float DOSE = 10.0f;
	CBaseEntity *patient = m_hTargetEnt;
	if( m_flMedicine <= 0.0f || !CanTreat( patient ))
		return false;

	const float dose = Q_min( Q_min( DOSE, m_flMedicine ), patient->pev->max_health - patient->pev->health );
	patient->TakeHealth( dose, DMG_GENERIC );
	m_flMedicine -= dose;
	return true;
}

void CAllyMedic::StartTask( Task_t *pTask )
{
	switch( pTask->iTask )
	{
	case TASK_MEDIC_ANNOUNCE:
		m_hTalkTarget = m_hTargetEnt;
		if( !IsTalking( ))
			PlaySentence( "MG_HEAL", 2.0f, VOL_NORM, ATTN_IDLE );
		TaskComplete();
		break;

	case TASK_MEDIC_REVIVE:
		{
			// kneels down beside the fallen one
			m_iTaskStatus = TASKSTATUS_RUNNING;
			int sequence = LookupSequence( "heal_crouch" );
			if( sequence < 0 )
				sequence = LookupActivity( ACT_MELEE_ATTACK2 );
			m_Activity = m_IdealActivity = ACT_RESET;
			pev->sequence = Q_max( sequence, 0 );
			pev->frame = 0;
			ResetSequenceInfo();
			EmitSoundScript( SOUND_HEAL.name );
		}
		break;

	case TASK_MEDIC_HEAL:
		m_iTaskStatus = TASKSTATUS_RUNNING;
		if( TargetDistance() <= pTask->flData && GiveMedicine( ))
		{
			EmitSoundScript( SOUND_HEAL.name );
			m_IdealActivity = ACT_MELEE_ATTACK2;
		}
		else TaskComplete();
		break;

	default:
		BaseClass::StartTask( pTask );
		break;
	}
}

void CAllyMedic::RunTask( Task_t *pTask )
{
	if( pTask->iTask == TASK_MEDIC_REVIVE )
	{
		if( !m_fSequenceFinished )
			return;
		CBaseMonster *monster = m_hRevive != NULL ? m_hRevive->MyMonsterPointer() : NULL;
		CTalkMonster *patient = monster ? monster->MyTalkMonsterPointer() : NULL;
		if( patient && patient->IsDown( ) && TargetDistance() <= 100.0f )
		{
			patient->Revive();
			if( !FStrEq( STRING( m_iszReviveMap ), STRING( gpGlobals->mapname )))
				m_iRevives = 0;
			m_iszReviveMap = gpGlobals->mapname;
			m_iRevives++;
			if( ai_hybrid_debug.value != 0.0f )
				ALERT( at_console, "ai %i: revives %i\n", entindex(), patient->entindex( ));
		}
		m_Activity = ACT_RESET;
		TaskComplete();
		return;
	}

	if( pTask->iTask != TASK_MEDIC_HEAL )
	{
		BaseClass::RunTask( pTask );
		return;
	}

	if( m_hTargetEnt == NULL || TargetDistance() > pTask->flData )
	{
		TaskComplete();
		return;
	}
	MakeIdealYaw( m_hTargetEnt->GetAbsOrigin( ));
	ChangeYaw( pev->yaw_speed );
	if( !m_fSequenceFinished )
		return;
	if( GiveMedicine( ))
	{
		EmitSoundScript( SOUND_HEAL.name );
		m_Activity = ACT_RESET;		// once more
	}
	else TaskComplete();
}

/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   This source code contains proprietary and confidential information of
*   Valve LLC and its suppliers.  Access to this code is restricted to
*   persons who have executed a written SDK license with Valve.  Any access,
*   use or distribution of this code by or to any unlicensed person is illegal.
*
****/
//=========================================================
// Alien slave monster
//=========================================================

#include	"islave.h"
#include "skill_values.h"
#include "entity_sounds.h"
#include "visuals.h"
#include "entity_templates.h"
#include "player.h"
#include "env_sprite.h"
#include "shake.h"
#include "ai_hybrid.h"
#include "alien_ai.h"

#define ISLAVE_SUMMON_DELAY	6.0f

enum
{
	SCHED_ISLAVE_COVER_AND_SUMMON = LAST_COMMON_SCHEDULE + 1,
	SCHED_ISLAVE_SUMMON,
	SCHED_ISLAVE_GIVE_CHARGE,
};

enum
{
	TASK_ISLAVE_SUMMON = LAST_COMMON_TASK + 1,
	TASK_ISLAVE_MAKE_CHARGE,
	TASK_ISLAVE_SEND_CHARGE,
	TASK_ISLAVE_EVADE,	// ai_aliens, 0: out of the line of fire, 1: back into sight
};

extern Schedule_t	slSlaveSummon[];
extern Schedule_t	slSlaveCoverAndSummon[];
extern Schedule_t	slSlaveGiveCharge[];

extern Schedule_t	slSlaveHeal[];

LINK_ENTITY_TO_CLASS( monster_alien_slave, CISlave );
LINK_ENTITY_TO_CLASS( monster_vortigaunt, CISlave );

BEGIN_DATADESC( CISlave )
	DEFINE_FIELD( m_iBravery, FIELD_INTEGER ),
	DEFINE_AUTO_ARRAY( m_pBeam, FIELD_EHANDLE ),
	DEFINE_FIELD( m_iBeams, FIELD_INTEGER ),
	DEFINE_FIELD( m_flNextAttack, FIELD_TIME ),
	DEFINE_FIELD( m_voicePitch, FIELD_INTEGER ),
	DEFINE_FIELD( m_hDead, FIELD_EHANDLE ),
	DEFINE_FIELD( m_bEvade, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_flNextPeek, FIELD_TIME ),
	DEFINE_FIELD( m_flEnergy, FIELD_FLOAT ),
	DEFINE_FIELD( m_flNextHealCheck, FIELD_TIME ),
	DEFINE_FIELD( m_fWasRevived, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_flFullHealth, FIELD_FLOAT ),
	DEFINE_FIELD( m_hFamiliar, FIELD_EHANDLE ),
	DEFINE_FIELD( m_flNextSummon, FIELD_TIME ),
	DEFINE_FIELD( m_fLastAttackWasCoil, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_iClawStrike, FIELD_INTEGER ),
END_DATADESC()

// colours of their own, a template can change all beams of one vortigaunt with them
static const visual_default_t VISUAL_ZAP_COLOR = visual_default_t( "Vortigaunt.ZapBeamColor" ).Color( 180, 255, 96 );
static const visual_default_t VISUAL_ARM_COLOR = visual_default_t( "Vortigaunt.ArmBeamColor" ).Color( 96, 128, 16 );
static const visual_default_t VISUAL_LIGHT_COLOR = visual_default_t( "Vortigaunt.BeamLightColor" ).Color( 255, 180, 96 );
static const visual_default_t VISUAL_ZAP_BEAM = visual_default_t( "Vortigaunt.ZapBeam" ).Model( "sprites/lgtning.spr" ).Alpha( 255 ).Beam( 50, 20 );
static const visual_default_t VISUAL_POWERUP_BEAM = visual_default_t( "Vortigaunt.PowerupBeam" ).Model( "sprites/lgtning.spr" ).Alpha( 64 ).Beam( 30, 80 );
static const visual_default_t VISUAL_REVIVAL_BEAM = visual_default_t( "Vortigaunt.RevivalBeam" ).Model( "sprites/lgtning.spr" ).Alpha( 255 ).Beam( 30, 80 );
static const visual_default_t VISUAL_POWERUP_LIGHT = visual_default_t( "Vortigaunt.PowerupLight" ).Radius( 120.0f );

static const visual_default_t VISUAL_SUMMON_BEAM = visual_default_t( "Vortigaunt.SummonBeam" ).Model( "sprites/lgtning.spr" ).Alpha( 192 ).Beam( 30, 80 );
static const visual_default_t VISUAL_COIL_BEAM = visual_default_t( "Vortigaunt.CoilBeam" ).Model( "sprites/lgtning.spr" ).Alpha( 255 ).Beam( 128, 20 ).Framerate( 10.0f ).Life( 0.2f ).Wave( VISUAL_WAVE_CYLINDER );
static const visual_default_t VISUAL_TRAIL_BEAM = visual_default_t( "Vortigaunt.MeleeTrailBeam" ).Model( "sprites/plasma.spr" ).Alpha( 128 ).Beam( 3, 0 ).Life( 0.5f );
static const visual_default_t VISUAL_SUMMON_SPRITE = visual_default_t( "Vortigaunt.SummonSprite" ).Model( "sprites/bexplo.spr" )
	.RenderMode( kRenderTransAdd ).Alpha( 255 ).RenderFx( kRenderFxNoDissipation ).Framerate( 20.0f );
static const visual_default_t VISUAL_HAND_GLOW = visual_default_t( "Vortigaunt.HandGlow" ).Model( "sprites/glow02.spr" )
	.RenderMode( kRenderTransAdd ).Alpha( 224 ).RenderFx( kRenderFxNoDissipation ).Scale( 0.25f );
static const visual_default_t VISUAL_SUMMON_LIGHT = visual_default_t( "Vortigaunt.SummonLight" ).Radius( 100.0f ).Life( 1.5f );
static const visual_default_t VISUAL_CHARGE_TOKEN = visual_default_t( "Vortigaunt.ChargeToken" ).Model( "sprites/xspark1.spr" )
	.RenderMode( kRenderTransAdd ).Color( 255, 255, 255 ).Alpha( 225 ).Framerate( 10.0f );

static const sound_script_default_t SOUND_ELECTRO = { "Vortigaunt.Electro", CHAN_STATIC,
	{ "weapons/electro4.wav" }, { 140, 160 }, 0.5f };
static const sound_script_default_t SOUND_GLOW_ARM = { "Vortigaunt.GlowArm", CHAN_BODY,
	{ "debris/zap3.wav", "debris/zap8.wav" }, { 70, 90 }, 0.7f };
static const sound_script_default_t SOUND_SUMMON_START = { "Vortigaunt.SummonStart", CHAN_BODY,
	{ "debris/beamstart1.wav" } };
static const sound_script_default_t SOUND_SUMMON_END = { "Vortigaunt.SummonEnd", CHAN_BODY,
	{ "debris/beamstart7.wav" }, PITCH_NORM, 0.9f };
static const sound_script_default_t SOUND_SUIT_ON = { "Vortigaunt.SuitOn", CHAN_ITEM,
	{ "items/suitchargeok1.wav" }, 150 };

// the colour of the shared visual if that of the effect names none
static visual_t Tinted( CBaseEntity *entity, const visual_default_t &standard, const visual_default_t &colour )
{
	visual_t visual = *entity->GetVisual( standard );
	if( !visual.Has( VISUAL_COLOR ))
	{
		memcpy( visual.color, entity->GetVisual( colour )->color, sizeof( visual.color ));
		visual.defined |= VISUAL_COLOR;
	}
	return visual;
}

// A ball of energy which flies to the player and charges the suit
class CChargeToken : public CBaseEntity
{
	DECLARE_CLASS( CChargeToken, CBaseEntity );
public:
	int ObjectCaps( void ) override { return ( CBaseEntity::ObjectCaps() & ~FCAP_ACROSS_TRANSITION ) | FCAP_DONT_SAVE; }

	void Hold( CBaseEntity *pOwner, float charge )
	{
		const visual_t *visual = pOwner->GetVisual( VISUAL_CHARGE_TOKEN );
		pev->classname = MAKE_STRING( "charge_token" );
		SET_MODEL( edict(), visual->model.c_str( ));
		ApplyVisual( this, visual, VISUAL_MODEL );
		pev->solid = SOLID_NOT;
		pev->health = charge;
		pev->owner = pOwner->edict();
		pev->movetype = MOVETYPE_FOLLOW;
		pev->aiment = pOwner->edict();
		pev->skin = pOwner->entindex();
		pev->body = 1;	// attachment
		Animate();
		SetThink( &CChargeToken::HoldThink );
		pev->nextthink = gpGlobals->time + 0.1f;
	}

	void Launch( CBaseEntity *pTarget, const Vector &origin )
	{
		pev->aiment = NULL;
		pev->skin = pev->body = 0;
		pev->movetype = MOVETYPE_FLY;
		pev->solid = SOLID_TRIGGER;
		UTIL_SetSize( pev, Vector( -8, -8, -8 ), Vector( 8, 8, 8 ));
		UTIL_SetOrigin( this, origin );
		m_hTarget = pTarget;
		pev->dmgtime = gpGlobals->time + 8.0f;
		m_flSpeed = 0.0f;
		SetTouch( &CChargeToken::PlayerTouch );
		SetThink( &CChargeToken::HuntThink );
		pev->nextthink = gpGlobals->time + 0.1f;
	}

	void Animate( void )
	{
		const int frames = Q_max( 1, MODEL_FRAMES( pev->modelindex ));
		pev->frame = (int)( pev->frame + 1 ) % frames;
	}

	void EXPORT HoldThink( void )
	{
		Animate();
		pev->nextthink = gpGlobals->time + 0.1f;
		if( !pev->owner || pev->owner->v.deadflag != DEAD_NO )
			UTIL_Remove( this );
	}

	void EXPORT HuntThink( void )
	{
		Animate();
		pev->nextthink = gpGlobals->time + 0.1f;
		if( m_hTarget == NULL || gpGlobals->time > pev->dmgtime )
		{
			UTIL_Remove( this );
			return;
		}
		m_flSpeed = Q_min( m_flSpeed + 40.0f, 320.0f );
		SetAbsVelocity(( m_hTarget->Center() - GetAbsOrigin()).Normalize() * m_flSpeed );
	}

	void EXPORT PlayerTouch( CBaseEntity *pOther )
	{
		if( pOther != m_hTarget )
			return;
		pOther->TakeArmor( pev->health );
		pOther->EmitSoundScript( "Vortigaunt.SuitOn" );
		SetTouch( NULL );
		UTIL_Remove( this );
	}

private:
	EHANDLE	m_hTarget;
	float	m_flSpeed;
};

LINK_ENTITY_TO_CLASS( charge_token, CChargeToken );

static const sound_script_default_t SOUND_BEAM_ZAP = { "Vortigaunt.BeamZap", CHAN_WEAPON, { "debris/zap1.wav" } };
static const sound_script_default_t SOUND_IDLE = { "Vortigaunt.Idle", CHAN_VOICE,
	{ "SLV_IDLE" }, PITCH_NORM, 0.85f };
static const sound_script_default_t SOUND_ALERT = { "Vortigaunt.Alert", CHAN_VOICE,
	{ "SLV_ALERT" }, PITCH_NORM, 0.85f };
static const sound_script_default_t SOUND_ZAP_POWERUP = { "Vortigaunt.ZapPowerup", CHAN_WEAPON,
	{ "debris/zap4.wav" } };
static const sound_script_default_t SOUND_ZAP_SHOOT = { "Vortigaunt.ZapShoot", CHAN_WEAPON,
	{ "hassault/hw_shoot1.wav" }, { 130, 160 } };
static const sound_script_default_t SOUND_PAIN = { "Vortigaunt.Pain", CHAN_WEAPON,
	{ "aslave/slv_pain1.wav", "aslave/slv_pain2.wav" } };
static const sound_script_default_t SOUND_DIE = { "Vortigaunt.Die", CHAN_WEAPON,
	{ "aslave/slv_die1.wav", "aslave/slv_die2.wav" } };

extern DLL_GLOBAL int		g_iSkillLevel;

//=========================================================
// Classify - indicates this monster's place in the 
// relationship table.
//=========================================================
int	CISlave :: Classify ( void )
{
	return m_iClass ? m_iClass : CLASS_ALIEN_MILITARY;
}


int CISlave::IRelationship( CBaseEntity *pTarget )
{
	if ( (pTarget->IsPlayer()) )
		if ( (pev->spawnflags & SF_MONSTER_WAIT_UNTIL_PROVOKED ) && ! (m_afMemory & bits_MEMORY_PROVOKED ))
			return R_NO;
	return CBaseMonster::IRelationship( pTarget );
}


void CISlave :: CallForHelp( char *szClassname, float flDist, EHANDLE hEnemy, Vector &vecLocation )
{
	// ALERT( at_aiconsole, "help " );

	// skip ones not on my netname
	if ( FStringNull( pev->netname ))
		return;

	CBaseEntity *pEntity = NULL;

	while(( pEntity = UTIL_FindEntityByString( pEntity, "netname", STRING( pev->netname ))) != NULL )
	{
		float d = (GetAbsOrigin() - pEntity->GetAbsOrigin()).Length();
		if (d < flDist)
		{
			CBaseMonster *pMonster = pEntity->MyMonsterPointer( );
			if (pMonster)
			{
				pMonster->m_afMemory |= bits_MEMORY_PROVOKED;
				pMonster->PushEnemy( hEnemy, vecLocation );
			}
		}
	}
}


//=========================================================
// ALertSound - scream
//=========================================================
void CISlave :: AlertSound( void )
{
	if ( m_hEnemy != NULL )
	{
		EmitSoundScript( Voice( "Vortigaunt.Alert" ), GetVoice() );

		CallForHelp( "monster_alien_slave", 512, m_hEnemy, m_vecEnemyLKP );
	}
}

//=========================================================
// IdleSound
//=========================================================
void CISlave :: IdleSound( void )
{
	if (RANDOM_LONG( 0, 2 ) == 0)
	{
		EmitSoundScript( Voice( "Vortigaunt.Idle" ), GetVoice() );
	}

#if 0
	int side = RANDOM_LONG( 0, 1 ) * 2 - 1;

	ClearBeams( );
	ArmBeam( side );

	UTIL_MakeAimVectors( GetAbsAngles() );
	Vector vecSrc = GetAbsOrigin() + gpGlobals->v_right * 2 * side;

	MESSAGE_BEGIN( MSG_PVS, SVC_TEMPENTITY, vecSrc );
		WRITE_BYTE( TE_DLIGHT );
		WRITE_COORD( vecSrc.x );	// X
		WRITE_COORD( vecSrc.y );	// Y
		WRITE_COORD( vecSrc.z );	// Z
		WRITE_BYTE( 8 );		// radius * 0.1
		WRITE_BYTE( 255 );		// r
		WRITE_BYTE( 180 );		// g
		WRITE_BYTE( 96 );		// b
		WRITE_BYTE( 10 );		// time * 10
		WRITE_BYTE( 0 );		// decay * 0.1
	MESSAGE_END( );

	EmitSoundScript( SOUND_BEAM_ZAP.name );
#endif
}

//=========================================================
// PainSound
//=========================================================
void CISlave :: PainSound( void )
{
	if (RANDOM_LONG( 0, 2 ) == 0)
	{
		EmitSoundScript( Voice( "Vortigaunt.Pain" ), GetVoice() );
	}
}

//=========================================================
// DieSound
//=========================================================

void CISlave :: DeathSound( void )
{
	EmitSoundScript( Voice( "Vortigaunt.Die" ), GetVoice() );
}


//=========================================================
// ISoundMask - returns a bit mask indicating which types
// of sounds this monster regards. 
//=========================================================
int CISlave :: ISoundMask ( void) 
{
	return	bits_SOUND_WORLD	|
			bits_SOUND_COMBAT	|
			bits_SOUND_DANGER	|
			bits_SOUND_PLAYER;
}


void CISlave::Killed( entvars_t *pevAttacker, int iGib )
{
	ClearBeams( );
	CSquadMonster::Killed( pevAttacker, iGib );
}

//=========================================================
// SetYawSpeed - allows each sequence to have a different
// turn rate associated with it.
//=========================================================
void CISlave :: SetYawSpeed ( void )
{
	int ys;

	switch ( m_Activity )
	{
	case ACT_WALK:		
		ys = 50;	
		break;
	case ACT_RUN:		
		ys = 70;
		break;
	case ACT_IDLE:		
		ys = 50;
		break;
	default:
		ys = 90;
		break;
	}

	pev->yaw_speed = ys;
}

//=========================================================
// HandleAnimEvent - catches the monster-specific messages
// that occur when tagged animation frames are played.
//
// Returns number of events handled, 0 if none.
//=========================================================
void CISlave :: HandleAnimEvent( MonsterEvent_t *pEvent )
{
	// ALERT( at_console, "event %d : %f\n", pEvent->event, pev->frame );
	switch( pEvent->event )
	{
		case ISLAVE_AE_CLAW:
		{
			m_iClawStrike++;
			if( CanBoostClaws( ))
				Claw( GetSkillValue( "islave_boosted_dmg_claw" ), DMG_SLASH | DMG_SHOCK, m_iClawStrike );
			else
				Claw( ClawDamage(), DMG_SLASH, 0 );
		}
		break;

		case ISLAVE_AE_CLAWRAKE:
		{
			Claw( ClawRakeDamage(), DMG_SLASH, 0 );
		}
		break;

		case ISLAVE_AE_ZAP_POWERUP:
		{
			// speed up attack depending on the difficulty
			pev->framerate = Q_max( GetSkillValue( "islave_zap_rate" ), 0.1f );

			UTIL_MakeAimVectors( GetAbsAngles() );

			if (m_iBeams == 0)
			{
				visual_t light = *GetVisual( VISUAL_POWERUP_LIGHT );
				if( !light.Has( VISUAL_COLOR ))
					memcpy( light.color, GetVisual( VISUAL_LIGHT_COLOR )->color, sizeof( light.color ));
				if( !light.Has( VISUAL_LIFE ))
					light.life = 2.0f / pev->framerate;
				SendVisualLight( GetAbsOrigin() + gpGlobals->v_forward * 2, &light );

			}
			if (m_hDead != NULL)
			{
				WackBeam( -1, m_hDead );
				WackBeam( 1, m_hDead );
			}
			else
			{
				ArmBeam( -1 );
				ArmBeam( 1 );
				BeamGlow( );
			}

			sound_modifier_t rising;
			rising.pitchShift = m_iBeams * 10;
			EmitSoundScript( Voice( "Vortigaunt.ZapPowerup" ), rising );
			pev->skin = m_iBeams / 2;
		}
		break;

		case ISLAVE_AE_ZAP_SHOOT:
		{
			ClearBeams( );

			if( m_hDead != NULL )
			{
				CBaseEntity *pFriend = m_hDead;
				m_hDead = NULL;

				if( CanBeRevived( pFriend ))
				{
					Revive( (CISlave *)pFriend );
					SpendEnergy( pev->max_health );
				}
				else if( IsWounded( pFriend ) && m_flEnergy > 0.0f )
				{
					const float amount = Q_min( GetSkillValue( "islave_dmg_zap" ), m_flEnergy );
					pFriend->TakeHealth( amount, DMG_GENERIC );
					SpendEnergy( amount );
				}
				else break;

				WackBeam( -1, pFriend );
				WackBeam( 1, pFriend );
				EmitSoundScript( Voice( "Vortigaunt.ZapShoot" ) );
				break;
			}
			if( WantsCoilAttack( ))
			{
				CoilAttack();
				break;
			}
			m_fLastAttackWasCoil = false;
			ClearMultiDamage();

			UTIL_MakeAimVectors( GetAbsAngles() );

			ZapBeam( -1 );
			ZapBeam( 1 );

			EmitSoundScript( Voice( "Vortigaunt.ZapShoot" ) );
			// STOP_SOUND( ENT(pev), CHAN_WEAPON, "debris/zap4.wav" );
			ApplyMultiDamage(pev, pev);

			m_flNextAttack = gpGlobals->time + RANDOM_FLOAT( 0.5, 4.0 );
			m_bEvade = AlienAI_Active( this );
		}
		break;

		case ISLAVE_AE_ZAP_DONE:
		{
			ClearBeams( );
		}
		break;

		default:
			CSquadMonster::HandleAnimEvent( pEvent );
			break;
	}
}

//=========================================================
// CheckRangeAttack1 - normal beam attack 
//=========================================================
BOOL CISlave :: CheckRangeAttack1 ( float flDot, float flDist )
{
	if (m_flNextAttack > gpGlobals->time)
	{
		return FALSE;
	}

	if( flDist > 64.0f && flDist <= ISLAVE_COIL_RADIUS && GetSkillValue( "islave_coil_attack" ) > 0.0f && !m_fLastAttackWasCoil )
		return TRUE;

	return CSquadMonster::CheckRangeAttack1( flDot, flDist );
}

//=========================================================
// CheckRangeAttack2 - check bravery and try to resurect dead comrades
//=========================================================
BOOL CISlave :: CheckRangeAttack2 ( float flDot, float flDist )
{
	return FALSE;

	if (m_flNextAttack > gpGlobals->time)
	{
		return FALSE;
	}

	m_hDead = NULL;
	m_iBravery = 0;

	CBaseEntity *pEntity = NULL;
	while ((pEntity = UTIL_FindEntityByClassname( pEntity, "monster_alien_slave" )) != NULL)
	{
		TraceResult tr;

		UTIL_TraceLine( EyePosition( ), pEntity->EyePosition( ), ignore_monsters, ENT(pev), &tr );
		if (tr.flFraction == 1.0 || tr.pHit == pEntity->edict())
		{
			if (pEntity->pev->deadflag == DEAD_DEAD)
			{
				float d = (GetAbsOrigin() - pEntity->GetAbsOrigin()).Length();
				if (d < flDist)
				{
					m_hDead = pEntity;
					flDist = d;
				}
				m_iBravery--;
			}
			else
			{
				m_iBravery++;
			}
		}
	}
	if (m_hDead != NULL)
		return TRUE;
	else
		return FALSE;
}


//=========================================================
// StartTask
//=========================================================
void CISlave :: StartTask ( Task_t *pTask )
{
	ClearBeams( );
	m_iClawStrike = 0;	// glow and trail belong to the strikes of one attack

	switch( pTask->iTask )
	{
	case TASK_ISLAVE_SUMMON:
		StartSummon();
		break;
	case TASK_ISLAVE_EVADE:
		{
			if( pTask->flData != 0.0f )
			{
				if( AlienAI_Peek( this ))
					TaskComplete();
				else TaskFail();
				break;
			}
			// the one in front stays in the open, the others look for cover first
			bool moves = false;
			if( m_hEnemy != NULL && !AlienAI_Distracts( this ))
				moves = AI_FindCover( this, m_vecEnemyLKP, m_hEnemy->pev->view_ofs, 64.0f, 384.0f ) != 0;
			if( moves || AlienAI_SideStep( this ))
				TaskComplete();
			else TaskFail();
		}
		break;
	case TASK_ISLAVE_MAKE_CHARGE:
		{
			const int sequence = LookupSequence( "updown" );
			if( sequence >= 0 )
			{
				pev->sequence = sequence;
				pev->frame = 0;
				ResetSequenceInfo();
				m_Activity = m_IdealActivity = ACT_ARM;
			}
			CChargeToken *pToken = GetClassPtr( (CChargeToken *)NULL );
			pToken->Hold( this, GetSkillValue( "vortigaunt_armor_charge" ));
			m_hCharge = pToken;
			TaskComplete();
		}
		break;
	case TASK_ISLAVE_SEND_CHARGE:
		{
			CBaseEntity *pPlayer = m_hTargetEnt;
			if( m_hCharge == NULL || !pPlayer || !pPlayer->IsPlayer( ))
			{
				TaskFail();
				break;
			}
			Vector origin, angles;
			GetAttachment( 0, origin, angles );
			SpendEnergy( m_hCharge->pev->health );
			((CChargeToken *)(CBaseEntity *)m_hCharge )->Launch( pPlayer, origin );
			m_hCharge = NULL;
			TaskComplete();
		}
		break;
	default:
		CSquadMonster :: StartTask ( pTask );
		break;
	}
}

void CISlave :: RunTask( Task_t *pTask )
{
	if( pTask->iTask != TASK_ISLAVE_SUMMON )
	{
		CSquadMonster::RunTask( pTask );
		return;
	}

	if( m_fSequenceFinished )
	{
		SummonFamiliar();
		ClearBeams();
		TaskComplete();
	}
}


//=========================================================
// Spawn
//=========================================================
void CISlave :: Spawn()
{
	Precache( );

	if (pev->model)
		SET_MODEL(ENT(pev), STRING(pev->model)); //LRC
	else
		SET_MODEL(ENT(pev), DefaultModel( ));
	UTIL_SetSize(pev, VEC_HUMAN_HULL_MIN, VEC_HUMAN_HULL_MAX);

	pev->solid			= SOLID_SLIDEBOX;
	pev->movetype		= MOVETYPE_STEP;
	m_bloodColor		= BLOOD_COLOR_GREEN;
	pev->effects		= 0;
	if (!pev->health) pev->health	= DefaultHealth();
	pev->view_ofs		= Vector ( 0, 0, 64 );// position of the eyes relative to monster's origin.
	m_flFieldOfView		= VIEW_FIELD_WIDE; // NOTE: we need a wide field of view so npc will notice player and say hello
	m_MonsterState		= MONSTERSTATE_NONE;
	m_afCapability		= bits_CAP_HEAR | bits_CAP_TURN_HEAD | bits_CAP_RANGE_ATTACK2 | bits_CAP_DOORS_GROUP;

	m_voicePitch		= RANDOM_LONG( 85, 110 );

	MonsterInit();
	m_flFullHealth = pev->health;

	// a leader starts with energy
	if( !m_flEnergy && FBitSet( pev->spawnflags, SF_SQUADMONSTER_LEADER ))
		m_flEnergy = MaxEnergy();
}

void CISlave :: KeyValue( KeyValueData *pkvd )
{
	if( FStrEq( pkvd->szKeyName, "energy" ))
	{
		m_flEnergy = Q_atof( KeyNumber( pkvd ));
		pkvd->fHandled = TRUE;
	}
	else if( FStrEq( pkvd->szKeyName, "weapons" ))
	{
		// not an inventory of weapons here: what it can call to its side
		pev->weapons = Q_atoi( KeyNumber( pkvd ));
		pkvd->fHandled = TRUE;
	}
	else BaseClass::KeyValue( pkvd );
}

void CISlave :: SpendEnergy( float energy )
{
	// may go below zero, a leader spends less
	m_flEnergy -= FBitSet( pev->spawnflags, SF_SQUADMONSTER_LEADER ) ? energy * 0.5f : energy;
}

bool CISlave :: IsWounded( CBaseEntity *pEntity ) const
{
	return pEntity && pEntity != this && pEntity->IsAlive() && pEntity->pev->health <= Q_min( pEntity->pev->max_health * 0.5f, 20.0f );
}

bool CISlave :: CanBeRevived( CBaseEntity *pEntity ) const
{
	if( !pEntity || pEntity->pev->deadflag != DEAD_DEAD || FBitSet( pEntity->pev->flags, FL_KILLME )
		|| !FClassnameIs( pEntity->pev, STRING( pev->classname )) || ((CISlave *)pEntity )->m_fWasRevived )
		return false;

	// room to stand up
	const Vector origin = pEntity->GetAbsOrigin() + Vector( 0.0f, 0.0f, 38.0f );
	TraceResult tr;
	UTIL_TraceHull( origin, origin - Vector( 0.0f, 0.0f, 2.0f ), dont_ignore_monsters, human_hull, pEntity->edict(), &tr );
	return !tr.fAllSolid && !tr.fStartSolid;
}

void CISlave :: Revive( CISlave *pDead )
{
	pDead->pev->health = pDead->m_flFullHealth;
	pDead->pev->rendermode = kRenderNormal;
	pDead->pev->renderamt = 255;
	pDead->pev->owner = NULL;	// its maker has counted the death already
	pDead->Spawn();
	pDead->m_fWasRevived = true;
	pDead->m_flEnergy = 0.0f;
	if( m_hEnemy != NULL )
		pDead->PushEnemy( m_hEnemy, m_vecEnemyLKP );
}

// Looks for a fallen or hurt friend and goes there
Schedule_t *CISlave :: GetHealSchedule( void )
{
	if( m_flEnergy <= 0.0f || gpGlobals->time < m_flNextHealCheck || HasConditions( bits_COND_CAN_MELEE_ATTACK1 ))
		return NULL;
	m_flNextHealCheck = gpGlobals->time + 2.0f;

	const bool canRevive = GetSkillValue( "islave_revival" ) > 0.0f;
	CBaseEntity *pEntity = NULL, *pBest = NULL;
	float best = 784.0f;

	while(( pEntity = UTIL_FindEntityByClassname( pEntity, STRING( pev->classname ))) != NULL )
	{
		const float dist = ( pEntity->GetAbsOrigin() - GetAbsOrigin()).Length();
		if( pEntity == this || dist >= best || !FVisible( pEntity->Center( )))
			continue;
		if(( canRevive && CanBeRevived( pEntity )) || IsWounded( pEntity ))
		{
			pBest = pEntity;
			best = dist;
		}
	}

	if( !pBest )
		return NULL;

	m_hDead = pBest;
	m_hTargetEnt = pBest;
	return slSlaveHeal;
}

//=========================================================
// Precache - precaches all resources this monster needs
//=========================================================
void CISlave :: Precache()
{
	for( const visual_default_t *visual : { &VISUAL_ZAP_COLOR, &VISUAL_ARM_COLOR, &VISUAL_LIGHT_COLOR, &VISUAL_ZAP_BEAM, &VISUAL_POWERUP_BEAM, &VISUAL_REVIVAL_BEAM, &VISUAL_POWERUP_LIGHT } )
		PrecacheVisual( *visual );
	if (pev->model)
		PRECACHE_MODEL((char*)STRING(pev->model)); //LRC
	else
		PRECACHE_MODEL( DefaultModel( ));
	PRECACHE_MODEL("sprites/lgtning.spr");
	PrecacheSoundScript( SOUND_BEAM_ZAP );
	PRECACHE_SOUND("weapons/electro4.wav");
	PRECACHE_SOUND("zombie/zo_pain2.wav");
	PRECACHE_SOUND("headcrab/hc_headbite.wav");
	PRECACHE_SOUND("weapons/cbar_miss1.wav");

	UTIL_PrecacheOther( "test_effect" );

	PrecacheSoundScript( "Vortigaunt.AttackHit", SOUND_NPC_ATTACK_HIT );
	PrecacheSoundScript( "Vortigaunt.AttackMiss", SOUND_NPC_ATTACK_MISS );
	PrecacheSoundScript( SOUND_PAIN );
	PrecacheSoundScript( SOUND_DIE );
	PrecacheSoundScript( SOUND_IDLE );
	PrecacheSoundScript( SOUND_ALERT );
	PrecacheSoundScript( SOUND_ZAP_POWERUP );
	PrecacheSoundScript( SOUND_ZAP_SHOOT );
	for( const sound_script_default_t *sound : { &SOUND_ELECTRO, &SOUND_GLOW_ARM, &SOUND_SUMMON_START, &SOUND_SUMMON_END, &SOUND_SUIT_ON } )
		PrecacheSoundScript( *sound );
	for( const visual_default_t *visual : { &VISUAL_SUMMON_BEAM, &VISUAL_COIL_BEAM, &VISUAL_TRAIL_BEAM, &VISUAL_SUMMON_SPRITE, &VISUAL_HAND_GLOW,
		&VISUAL_SUMMON_LIGHT, &VISUAL_CHARGE_TOKEN } )
		PrecacheVisual( *visual );

	if( FamiliarName( ))
	{
		UTIL_PrecacheOther( FamiliarName( ));
		EntityTemplates_PrecacheChildren( this, FamiliarName( ));
	}
}	


//=========================================================
// TakeDamage - get provoked when injured
//=========================================================

int CISlave :: TakeDamage( entvars_t* pevInflictor, entvars_t* pevAttacker, float flDamage, int bitsDamageType)
{
	// don't slash one of your own
	if ((bitsDamageType & DMG_SLASH) && pevAttacker && IRelationship( Instance(pevAttacker) ) < R_DL)
		return 0;

	//LRC - if my player reaction has been overridden, leave this alone
	if (m_iPlayerReact == 0)
		m_afMemory |= bits_MEMORY_PROVOKED;

	return CSquadMonster::TakeDamage(pevInflictor, pevAttacker, flDamage, bitsDamageType);
}


void CISlave::TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType)
{
	// rules of a template replace what the monster does on its own
	if( EntityTemplates_ReplacesTraceAttack( this ))
	{
		CBaseMonster::TraceAttack( pevAttacker, flDamage, vecDir, ptr, bitsDamageType );
		return;
	}

	if (bitsDamageType & DMG_SHOCK)
		return;

	CSquadMonster::TraceAttack( pevAttacker, flDamage, vecDir, ptr, bitsDamageType );
}


//=========================================================
// AI Schedules Specific to this monster
//=========================================================



// primary range attack
Task_t	tlSlaveAttack1[] =
{
	{ TASK_STOP_MOVING,			0				},
	{ TASK_FACE_IDEAL,			(float)0		},
	{ TASK_RANGE_ATTACK1,		(float)0		},
};

Schedule_t	slSlaveAttack1[] =
{
	{ 
		tlSlaveAttack1,
		ARRAYSIZE ( tlSlaveAttack1 ), 
		bits_COND_CAN_MELEE_ATTACK1 |
		bits_COND_HEAR_SOUND |
		bits_COND_HEAVY_DAMAGE, 

		bits_SOUND_DANGER,
		"Slave Range Attack1"
	},
};


// to a friend who is down or hurt, then the zap as the attack
Task_t	tlSlaveHeal[] =
{
	{ TASK_STOP_MOVING,				0 },
	{ TASK_MOVE_TO_TARGET_RANGE,	(float)128 },
	{ TASK_FACE_TARGET,				0 },
	{ TASK_PLAY_SEQUENCE,			(float)ACT_RANGE_ATTACK1 },
};

Schedule_t	slSlaveHeal[] =
{
	{
		tlSlaveHeal,
		ARRAYSIZE( tlSlaveHeal ),
		bits_COND_CAN_MELEE_ATTACK1 |
		bits_COND_HEAVY_DAMAGE |
		bits_COND_HEAR_SOUND,
		bits_SOUND_DANGER,
		"Slave Heal or Revive"
	},
};

Task_t	tlSlaveSummon[] =
{
	{ TASK_STOP_MOVING,				0 },
	{ TASK_FACE_ENEMY,				0 },
	{ TASK_ISLAVE_SUMMON,			0 },
};

Schedule_t	slSlaveSummon[] =
{
	{ tlSlaveSummon, ARRAYSIZE( tlSlaveSummon ), bits_COND_NEW_ENEMY, 0, "Slave Summon" },
};

// hurt: out of sight first, then help is called
Task_t	tlSlaveCoverAndSummon[] =
{
	{ TASK_SET_FAIL_SCHEDULE,		(float)SCHED_ISLAVE_SUMMON },
	{ TASK_STOP_MOVING,				0 },
	{ TASK_FIND_COVER_FROM_ENEMY,	0 },
	{ TASK_RUN_PATH,				0 },
	{ TASK_WAIT_FOR_MOVEMENT,		0 },
	{ TASK_REMEMBER,				(float)bits_MEMORY_INCOVER },
	{ TASK_FACE_ENEMY,				0 },
	{ TASK_ISLAVE_SUMMON,			0 },
};

Schedule_t	slSlaveCoverAndSummon[] =
{
	{ tlSlaveCoverAndSummon, ARRAYSIZE( tlSlaveCoverAndSummon ), bits_COND_NEW_ENEMY, 0, "Slave Cover and Summon" },
};

Task_t	tlSlaveGiveCharge[] =
{
	{ TASK_STOP_MOVING,				0 },
	{ TASK_FACE_TARGET,				0 },
	{ TASK_ISLAVE_MAKE_CHARGE,		0 },
	{ TASK_WAIT,					0.6f },
	{ TASK_ISLAVE_SEND_CHARGE,		0 },
	{ TASK_WAIT,					0.5f },
};

Schedule_t	slSlaveGiveCharge[] =
{
	{ tlSlaveGiveCharge, ARRAYSIZE( tlSlaveGiveCharge ), bits_COND_NEW_ENEMY | bits_COND_HEAVY_DAMAGE, 0, "Slave Give Charge" },
};

// ai_aliens: after a shot out of the way, and back into sight for the next one
Task_t	tlSlaveEvade[] =
{
	{ TASK_STOP_MOVING,				0 },
	{ TASK_ISLAVE_EVADE,			0 },
	{ TASK_WAIT_FOR_MOVEMENT,		0 },
	{ TASK_FACE_ENEMY,				0 },
};

Schedule_t	slSlaveEvade[] =
{
	{ tlSlaveEvade, ARRAYSIZE( tlSlaveEvade ), bits_COND_CAN_MELEE_ATTACK1 | bits_COND_HEAVY_DAMAGE | bits_COND_HEAR_SOUND, bits_SOUND_DANGER, "Slave Evade" },
};

Task_t	tlSlavePeek[] =
{
	{ TASK_STOP_MOVING,				0 },
	{ TASK_ISLAVE_EVADE,			1 },
	{ TASK_WAIT_FOR_MOVEMENT,		0 },
	{ TASK_FACE_ENEMY,				0 },
};

Schedule_t	slSlavePeek[] =
{
	{ tlSlavePeek, ARRAYSIZE( tlSlavePeek ), bits_COND_CAN_RANGE_ATTACK1 | bits_COND_CAN_MELEE_ATTACK1 | bits_COND_HEAVY_DAMAGE | bits_COND_HEAR_SOUND, bits_SOUND_DANGER, "Slave Peek" },
};

// charges behind its cover
Task_t	tlSlaveHide[] =
{
	{ TASK_STOP_MOVING,				0 },
	{ TASK_SET_ACTIVITY,			(float)ACT_IDLE },
	{ TASK_WAIT_FACE_ENEMY,			0.5f },
};

Schedule_t	slSlaveHide[] =
{
	{ tlSlaveHide, ARRAYSIZE( tlSlaveHide ), bits_COND_NEW_ENEMY | bits_COND_CAN_MELEE_ATTACK1 | bits_COND_LIGHT_DAMAGE | bits_COND_HEAVY_DAMAGE | bits_COND_HEAR_SOUND, bits_SOUND_DANGER, "Slave Hide" },
};

Schedule_t *CISlave::GetTacticSchedule( void )
{
	if( !AlienAI_Active( this ) || m_hEnemy == NULL || HasConditions( bits_COND_ENEMY_DEAD | bits_COND_NEW_ENEMY | bits_COND_CAN_MELEE_ATTACK1 ))
		return NULL;

	if( m_bEvade )
	{
		m_bEvade = false;
		AlienAI_Log( this, AlienAI_Distracts( this ) ? "steps aside, stays out" : "gets out of the way" );
		return slSlaveEvade;
	}

	if( HasConditions( bits_COND_CAN_RANGE_ATTACK1 ))
		return NULL;

	if( AlienAI_Distracts( this ))
	{
		// keeps at it while the others charge
		if(( m_vecEnemyLKP - GetAbsOrigin( )).Length() <= 256.0f )
			return NULL;
		AlienAI_Log( this, "pushes on" );
		return CSquadMonster::GetScheduleOfType( SCHED_CHASE_ENEMY );
	}

	if( !HasConditions( bits_COND_SEE_ENEMY ))
	{
		if( gpGlobals->time < m_flNextAttack )
			return slSlaveHide;
		// ready again: step out, or go after it if that does not work
		if( gpGlobals->time >= m_flNextPeek )
		{
			m_flNextPeek = gpGlobals->time + 3.0f;
			AlienAI_Log( this, "steps out" );
			return slSlavePeek;
		}
	}
	return NULL;
}

DEFINE_CUSTOM_SCHEDULES( CISlave )
{
	slSlaveEvade,
	slSlavePeek,
	slSlaveHide,
	slSlaveSummon,
	slSlaveCoverAndSummon,
	slSlaveGiveCharge,
	slSlaveAttack1,
	slSlaveHeal,
};

IMPLEMENT_CUSTOM_SCHEDULES( CISlave, CSquadMonster );


//=========================================================
//=========================================================
Schedule_t *CISlave :: GetSchedule( void )
{
	ClearBeams( );

/*
	if (pev->spawnflags)
	{
		pev->spawnflags = 0;
		return GetScheduleOfType( SCHED_RELOAD );
	}
*/

	if ( HasConditions( bits_COND_HEAR_SOUND ) )
	{
		CSound *pSound;
		pSound = PBestSound();

		ASSERT( pSound != NULL );

		if ( pSound && (pSound->m_iType & bits_SOUND_DANGER) )
			return GetScheduleOfType( SCHED_TAKE_COVER_FROM_BEST_SOUND );
		if ( pSound->m_iType & bits_SOUND_COMBAT )
			m_afMemory |= bits_MEMORY_PROVOKED;
	}

	// a friend comes first while nobody is at its throat
	m_hDead = NULL;
	if( m_MonsterState == MONSTERSTATE_COMBAT || m_MonsterState == MONSTERSTATE_ALERT || m_MonsterState == MONSTERSTATE_IDLE )
	{
		if( Schedule_t *pHeal = GetHealSchedule( ))
			return pHeal;
	}

	// idle next to a friend whose suit is nearly empty
	if(( m_MonsterState == MONSTERSTATE_IDLE || m_MonsterState == MONSTERSTATE_ALERT ) && !HasConditions( bits_COND_SEE_ENEMY | bits_COND_NEW_ENEMY ))
	{
		CBasePlayer *pPlayer = (CBasePlayer *)UTIL_PlayerByIndex( 1 );
		if( WantsToCharge( pPlayer ))
		{
			m_hTargetEnt = pPlayer;
			return slSlaveGiveCharge;
		}
	}

	// a hurt one flees as before, below
	if( m_MonsterState == MONSTERSTATE_COMBAT && pev->health >= 20 )
	{
		if( Schedule_t *tactic = GetTacticSchedule( ))
			return tactic;
	}

	switch (m_MonsterState)
	{
	case MONSTERSTATE_COMBAT:
// dead enemy
		if ( HasConditions( bits_COND_ENEMY_DEAD ) )
		{
			// call base class, all code to handle dead enemies is centralized there.
			return CBaseMonster :: GetSchedule();
		}

		if (pev->health < 20 || m_iBravery < 0)
		{
			if (!HasConditions( bits_COND_CAN_MELEE_ATTACK1 ))
			{
				if( HasConditions( bits_COND_LIGHT_DAMAGE | bits_COND_HEAVY_DAMAGE | bits_COND_SEE_ENEMY ) && CanSummon( ))
					return slSlaveCoverAndSummon;

				m_failSchedule = SCHED_CHASE_ENEMY;
				if (HasConditions( bits_COND_LIGHT_DAMAGE | bits_COND_HEAVY_DAMAGE))
				{
					return GetScheduleOfType( SCHED_TAKE_COVER_FROM_ENEMY );
				}
				if ( HasConditions ( bits_COND_SEE_ENEMY ) && HasConditions ( bits_COND_ENEMY_FACING_ME ) )
				{
					// ALERT( at_console, "exposed\n");
					return GetScheduleOfType( SCHED_TAKE_COVER_FROM_ENEMY );
				}
			}
		}
		break;
	}
	return CSquadMonster::GetSchedule( );
}


Schedule_t *CISlave :: GetScheduleOfType ( int Type ) 
{
	switch	( Type )
	{
	case SCHED_FAIL:
		if (HasConditions( bits_COND_CAN_MELEE_ATTACK1 ))
		{
			return CSquadMonster :: GetScheduleOfType( SCHED_MELEE_ATTACK1 ); ;
		}
		// fall through
	case SCHED_CHASE_ENEMY_FAILED:
		// an enemy out of reach: something small can get there
		if( m_MonsterState == MONSTERSTATE_COMBAT && m_hEnemy != NULL && CanSummon( ))
			return slSlaveSummon;
		break;
	case SCHED_ISLAVE_SUMMON:
		return slSlaveSummon;
	case SCHED_ISLAVE_COVER_AND_SUMMON:
		return slSlaveCoverAndSummon;
	case SCHED_ISLAVE_GIVE_CHARGE:
		return slSlaveGiveCharge;
	case SCHED_RANGE_ATTACK1:
		return slSlaveAttack1;
	case SCHED_RANGE_ATTACK2:
		return slSlaveAttack1;
	}
	return CSquadMonster :: GetScheduleOfType( Type );
}


//=========================================================
// ArmBeam - small beam from arm to nearby geometry
//=========================================================

// the beam has the colour of its own visual or the shared one
CBeam *CISlave :: CreateBeam( const visual_default_t &standard, const visual_default_t &colour )
{
	const visual_t *visual = GetVisual( standard );
	CBeam *beam = CreateBeamFromVisual( visual );
	if( beam && !visual->Has( VISUAL_COLOR ))
	{
		const visual_t *shared = GetVisual( colour );
		beam->SetColor( shared->color[0], shared->color[1], shared->color[2] );
	}
	return beam;
}

void CISlave :: ArmBeam( int side )
{
	TraceResult tr;
	float flDist = 1.0;
	
	if (m_iBeams >= ISLAVE_MAX_BEAMS)
		return;

	UTIL_MakeAimVectors( GetAbsAngles() );
	Vector vecSrc = GetAbsOrigin() + gpGlobals->v_up * 36 + gpGlobals->v_right * side * 16 + gpGlobals->v_forward * 32;

	for (int i = 0; i < 3; i++)
	{
		Vector vecAim = gpGlobals->v_right * side * RANDOM_FLOAT( 0, 1 ) + gpGlobals->v_up * RANDOM_FLOAT( -1, 1 );
		TraceResult tr1;
		UTIL_TraceLine ( vecSrc, vecSrc + vecAim * 512, dont_ignore_monsters, ENT( pev ), &tr1);
		if (flDist > tr1.flFraction)
		{
			tr = tr1;
			flDist = tr.flFraction;
		}
	}

	// Couldn't find anything close enough
	if ( flDist == 1.0 )
		return;

	DecalGunshot(&tr, BULLET_PLAYER_CROWBAR, vecSrc, tr.vecEndPos);

	m_pBeam[m_iBeams] = CreateBeam( VISUAL_POWERUP_BEAM, VISUAL_ARM_COLOR );
	if (!m_pBeam[m_iBeams])
		return;

	m_pBeam[m_iBeams]->PointEntInit( tr.vecEndPos, entindex( ) );
	m_pBeam[m_iBeams]->SetEndAttachment( side < 0 ? 2 : 1 );
	m_pBeam[m_iBeams]->pev->spawnflags |= SF_BEAM_TEMPORARY;	// not into savegames and the next map
	m_iBeams++;
}


//=========================================================
// BeamGlow - brighten all beams
//=========================================================
void CISlave :: BeamGlow( )
{
	int b = m_iBeams * 32;
	if (b > 255)
		b = 255;

	HandGlow( -1, Q_max( b, 32 ));
	HandGlow( 1, Q_max( b, 32 ));

	for (int i = 0; i < m_iBeams; i++)
	{
		if (m_pBeam[i] && m_pBeam[i]->GetBrightness() != 255) 
		{
			m_pBeam[i]->SetBrightness( b );
		}
	}
}


//=========================================================
// WackBeam - regenerate dead colleagues
//=========================================================
void CISlave :: WackBeam( int side, CBaseEntity *pEntity )
{
	Vector vecDest;
	float flDist = 1.0;
	
	if (m_iBeams >= ISLAVE_MAX_BEAMS)
		return;

	if (pEntity == NULL)
		return;

	m_pBeam[m_iBeams] = CreateBeam( VISUAL_REVIVAL_BEAM, VISUAL_ZAP_COLOR );
	if (!m_pBeam[m_iBeams])
		return;

	m_pBeam[m_iBeams]->PointEntInit( pEntity->Center(), entindex( ) );
	m_pBeam[m_iBeams]->SetEndAttachment( side < 0 ? 2 : 1 );
	m_pBeam[m_iBeams]->pev->spawnflags |= SF_BEAM_TEMPORARY;
	m_iBeams++;
}

//=========================================================
// ZapBeam - heavy damage directly forward
//=========================================================
void CISlave :: ZapBeam( int side )
{
	Vector vecSrc, vecAim;
	TraceResult tr;
	CBaseEntity *pEntity;

	if (m_iBeams >= ISLAVE_MAX_BEAMS)
		return;

	vecSrc = GetAbsOrigin() + gpGlobals->v_up * 36;
	vecAim = ShootAtEnemy( vecSrc );
	float deflection = 0.01;
	vecAim = vecAim + side * gpGlobals->v_right * RANDOM_FLOAT( 0, deflection ) + gpGlobals->v_up * RANDOM_FLOAT( -deflection, deflection );
	UTIL_TraceLine ( vecSrc, vecSrc + vecAim * 1024, dont_ignore_monsters, ENT( pev ), &tr);

	m_pBeam[m_iBeams] = CreateBeam( VISUAL_ZAP_BEAM, VISUAL_ZAP_COLOR );
	if (!m_pBeam[m_iBeams])
		return;

	m_pBeam[m_iBeams]->PointEntInit( tr.vecEndPos, entindex( ) );
	m_pBeam[m_iBeams]->SetEndAttachment( side < 0 ? 2 : 1 );
	m_pBeam[m_iBeams]->pev->spawnflags |= SF_BEAM_TEMPORARY;
	m_iBeams++;

	pEntity = CBaseEntity::Instance(tr.pHit);
	if (pEntity != NULL && pEntity->pev->takedamage)
	{
		pEntity->TraceAttack( pev, ZapDamage(), vecAim.Normalize(), &tr, DMG_SHOCK );

		if( FBitSet( pEntity->pev->flags, FL_CLIENT | FL_MONSTER ) && pEntity->IsAlive( ))
		{
			// it heals itself first, the rest is kept for others
			const float healed = Q_max( 0.0f, Q_min( GetSkillValue( "islave_dmg_zap" ), pev->max_health - pev->health ));
			if( healed > 0.0f )
				TakeHealth( healed, DMG_GENERIC );
			m_flEnergy = Q_min( m_flEnergy + GetSkillValue( "islave_dmg_zap" ) - healed, MaxEnergy( ));
		}
	}
	UTIL_EmitAmbientSound( ENT(pev), tr.vecEndPos, "weapons/electro4.wav", 0.5, ATTN_NORM, 0, RANDOM_LONG( 140, 160 ) );
}


//=========================================================
// ClearBeams - remove all beams
//=========================================================
void CISlave :: ClearBeams( )
{
	for (int i = 0; i < ISLAVE_MAX_BEAMS; i++)
	{
		if (m_pBeam[i])
		{
			UTIL_Remove( m_pBeam[i] );
			m_pBeam[i] = NULL;
		}
	}
	m_iBeams = 0;
	pev->skin = 0;

	for( EHANDLE &glow : m_hHandGlow )
	{
		if( glow != NULL )
			UTIL_Remove( glow );
		glow = NULL;
	}

	StopSoundScript( "Vortigaunt.ZapPowerup" );
}

void CISlave :: UpdateOnRemove( void )
{
	ClearBeams();
	if( m_hCharge != NULL )
		UTIL_Remove( m_hCharge );
	CSquadMonster::UpdateOnRemove();
}

void CISlave :: HandGlow( int side, int brightness )
{
	EHANDLE &glow = m_hHandGlow[side < 0 ? 0 : 1];
	CSprite *pSprite = (CSprite *)(CBaseEntity *)glow;

	if( !pSprite )
	{
		const visual_t visual = Tinted( this, VISUAL_HAND_GLOW, VISUAL_ZAP_COLOR );
		pSprite = CreateSpriteFromVisual( &visual, GetAbsOrigin( ));
		if( !pSprite )
			return;
		pSprite->SetAttachment( edict(), side < 0 ? 2 : 1 );
		pSprite->pev->spawnflags |= SF_SPRITE_TEMPORARY;
		glow = pSprite;
	}
	pSprite->SetBrightness( brightness );
	pSprite->SetScale( brightness / 255.0f * 0.3f );
}

// the leader and anyone with energy to spare charge their claws
bool CISlave :: CanBoostClaws( void ) const
{
	return GetSkillValue( "islave_arm_boost" ) > 0.0f && ( FBitSet( pev->spawnflags, SF_SQUADMONSTER_LEADER ) || m_flEnergy > 0.0f );
}

// "strike": number of the boosted strike, 0 without boost
CBaseEntity *CISlave :: Claw( float damage, int damageType, int strike )
{
	if( strike == 1 || strike == 2 )
	{
		const int side = strike == 1 ? -1 : 1;
		HandGlow( side, 224 );
		const visual_t trail = Tinted( this, VISUAL_TRAIL_BEAM, VISUAL_ARM_COLOR );
		SendVisualTrail( this, side < 0 ? 2 : 1, &trail );
		EmitSoundScript( "Vortigaunt.GlowArm" );
	}

	CBaseEntity *pHurt = CheckTraceHullAttack( 70, damage, damageType );
	if( pHurt )
	{
		if( pHurt->pev->flags & ( FL_MONSTER | FL_CLIENT ))
		{
			pHurt->pev->punchangle.z = -18;
			pHurt->pev->punchangle.x = 5;
		}
		EmitSoundScript( Voice( "Vortigaunt.AttackHit" ), GetVoice() );
	}
	else EmitSoundScript( Voice( "Vortigaunt.AttackMiss" ), GetVoice() );

	return pHurt;
}

// against an enemy close by, or to heal two friends at once
bool CISlave :: WantsCoilAttack( void )
{
	if( GetSkillValue( "islave_coil_attack" ) <= 0.0f )
		return false;

	if( m_Activity == ACT_SPECIAL_ATTACK1 && m_pCine )
		return true;

	if( m_hEnemy != NULL && !m_fLastAttackWasCoil && ( m_hEnemy->GetAbsOrigin() - GetAbsOrigin()).Length() <= ISLAVE_COIL_RADIUS )
		return true;

	if( m_flEnergy <= 0.0f )
		return false;

	int wounded = 0;
	CBaseEntity *pEntity = NULL;
	while(( pEntity = UTIL_FindEntityInSphere( pEntity, GetAbsOrigin(), ISLAVE_COIL_RADIUS )) != NULL )
	{
		if( FClassnameIs( pEntity->pev, STRING( pev->classname )) && IsWounded( pEntity ))
			wounded++;
	}
	return wounded >= 2;
}

void CISlave :: CoilAttack( void )
{
	const visual_t visual = Tinted( this, VISUAL_COIL_BEAM, VISUAL_ZAP_COLOR );
	SendVisualWave( GetAbsOrigin() + Vector( 0, 0, 16 ), ISLAVE_COIL_RADIUS * 5.0f, &visual );
	SendVisualWave( GetAbsOrigin() + Vector( 0, 0, 48 ), ISLAVE_COIL_RADIUS * 2.0f, &visual );
	UTIL_ScreenShake( GetAbsOrigin(), 3.0f, 40.0f, 1.0f, ISLAVE_COIL_RADIUS );
	EmitSoundScript( Voice( "Vortigaunt.Electro" ) );

	const Vector center = Center();
	const float damage = GetSkillValue( "islave_dmg_coil" );
	CBaseEntity *pEntity = NULL;

	while(( pEntity = UTIL_FindEntityInSphere( pEntity, GetAbsOrigin(), ISLAVE_COIL_RADIUS )) != NULL )
	{
		if( pEntity == this || pEntity->pev->takedamage == DAMAGE_NO )
			continue;

		if( pEntity->MyMonsterPointer() && IRelationship( pEntity ) == R_AL )
		{
			// its own kind gets energy instead of the shock
			if( IsWounded( pEntity ) && m_flEnergy > 0.0f && FClassnameIs( pEntity->pev, STRING( pev->classname )))
			{
				const float amount = Q_min( GetSkillValue( "islave_dmg_zap" ), m_flEnergy );
				pEntity->TakeHealth( amount, DMG_GENERIC );
				SpendEnergy( amount );
			}
			continue;
		}

		TraceResult tr;
		UTIL_TraceLine( center, pEntity->Center(), dont_ignore_monsters, edict(), &tr );
		if( tr.flFraction < 1.0f && tr.pHit != pEntity->edict( ))
			continue;

		const float share = 1.0f - ( pEntity->Center() - center ).Length() / ( ISLAVE_COIL_RADIUS * 1.5f );
		if( share > 0.0f )
			pEntity->TakeDamage( pev, pev, damage * share, DMG_SHOCK );
	}

	m_fLastAttackWasCoil = true;
	m_flNextAttack = gpGlobals->time + RANDOM_FLOAT( 0.9f, 4.0f );
}

int CISlave :: SequenceForActivity( Activity activity )
{
	// a scripted special attack is the ring
	if( activity == ACT_SPECIAL_ATTACK1 && m_pCine )
		return LookupSequence( "zapattack1" );
	return CSquadMonster::SequenceForActivity( activity );
}

const char *CISlave :: FamiliarName( void ) const
{
	if( FBitSet( pev->weapons, ISLAVE_SNARKS ))
		return "monster_snark";
	if( FBitSet( pev->weapons, ISLAVE_HEADCRABS ))
		return "monster_headcrab";
	return NULL;
}

// one at a time
bool CISlave :: CanSummon( void )
{
	return FamiliarName() && gpGlobals->time >= m_flNextSummon && ( m_hFamiliar == NULL || !m_hFamiliar->IsAlive( ));
}

Vector CISlave :: FamiliarPosition( void ) const
{
	UTIL_MakeVectors( GetAbsAngles( ));
	return GetAbsOrigin() + gpGlobals->v_forward * 48.0f + Vector( 0, 0, 20 );
}

bool CISlave :: HasRoomAt( const Vector &position ) const
{
	TraceResult tr;
	UTIL_TraceHull( position, position - Vector( 0, 0, 1 ), dont_ignore_monsters, head_hull, const_cast<edict_t *>( pev->pContainingEntity ), &tr );
	return !tr.fStartSolid && !tr.fAllSolid;
}

void CISlave :: StartSummon( void )
{
	const Vector position = FamiliarPosition();
	m_flNextSummon = gpGlobals->time + ISLAVE_SUMMON_DELAY;	// also after a failure, not to try all the time

	if( !FamiliarName() || !HasRoomAt( position ))
	{
		TaskFail();
		return;
	}

	m_IdealActivity = ACT_CROUCH;
	EmitSoundScript( "Vortigaunt.SummonStart" );
	const visual_t light = Tinted( this, VISUAL_SUMMON_LIGHT, VISUAL_LIGHT_COLOR );
	SendVisualLight( position, &light );
	HandGlow( -1, 224 );
	HandGlow( 1, 224 );

	const visual_t visual = Tinted( this, VISUAL_SUMMON_BEAM, VISUAL_ZAP_COLOR );
	for( int attachment = 1; attachment <= 2 && m_iBeams < ISLAVE_MAX_BEAMS; attachment++ )
	{
		CBeam *pBeam = CreateBeamFromVisual( &visual );
		if( !pBeam )
			break;
		pBeam->PointEntInit( position, entindex( ));
		pBeam->SetEndAttachment( attachment );
		pBeam->pev->spawnflags |= SF_BEAM_TEMPORARY;
		m_pBeam[m_iBeams++] = pBeam;
	}
}

void CISlave :: SummonFamiliar( void )
{
	const Vector position = FamiliarPosition();
	if( !HasRoomAt( position ))
		return;

	CBaseEntity *pChild = EntityTemplates_CreateChild( this, FamiliarName( ));
	if( !pChild )
		return;
	pChild->SetAbsOrigin( position );
	pChild->SetAbsAngles( GetAbsAngles( ));
	pChild->pev->owner = edict();
	// on the side of its master
	if( CBaseMonster *pMonster = pChild->MyMonsterPointer( ))
		pMonster->m_iClass = Classify();
	if( DispatchSpawn( pChild->edict( )) < 0 )
	{
		UTIL_Remove( pChild );
		return;
	}

	const visual_t visual = Tinted( this, VISUAL_SUMMON_SPRITE, VISUAL_ARM_COLOR );
	if( CSprite *pSprite = CreateSpriteFromVisual( &visual, position ))
		pSprite->AnimateAndDie( visual.framerate.max );
	EmitSoundScript( "Vortigaunt.SummonEnd" );

	m_hFamiliar = pChild;
	if( CBaseMonster *pMonster = pChild->MyMonsterPointer( ))
	{
		if( m_hEnemy != NULL )
			pMonster->PushEnemy( m_hEnemy, m_vecEnemyLKP );
	}
}

bool CISlave :: WantsToCharge( CBasePlayer *pPlayer )
{
	return pPlayer && m_flEnergy > 0.0f && m_hCharge == NULL && GetSkillValue( "vortigaunt_armor_charge" ) > 0.0f
		&& pPlayer->IsAlive() && pPlayer->HasWeapon( WEAPON_SUIT ) && IRelationship( pPlayer ) == R_AL
		&& pPlayer->pev->armorvalue < pPlayer->MaxArmor() * 0.25f
		&& ( pPlayer->GetAbsOrigin() - GetAbsOrigin()).Length() < 128.0f && FVisible( pPlayer );
}


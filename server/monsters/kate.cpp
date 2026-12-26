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
// monster_kate: a guard who also fights with her feet and hands and limps when badly hurt.
// Ported from halflife-featureful.

#include "barney.h"
#include "animation.h"
#include "entity_sounds.h"
#include "skill_values.h"
#include "filesystem_utils.h"

#define KATE_AE_KICK		6
#define KATE_LIMP_HEALTH	40.0f

static const sound_script_default_t SOUND_PAIN = { "Kate.Pain", CHAN_VOICE, { "kate/ka_pain1.wav", "kate/ka_pain2.wav" } };
static const sound_script_default_t SOUND_DIE = { "Kate.Die", CHAN_VOICE, { "kate/ka_die1.wav" } };
static const sound_script_default_t SOUND_FIRE = { "Kate.FirePistol", CHAN_WEAPON, { "kate/ka_attack2.wav" } };
static const sound_script_default_t SOUND_KICK = { "Kate.Kick", CHAN_ITEM, { "common/kick.wav" } };
static const sound_script_default_t SOUND_PUNCH = { "Kate.Punch", CHAN_ITEM, { "common/punch.wav" } };

static string_t ModelOr( const char *own, const char *fallback )
{
	if( fs::FileExists( own ))
		return MAKE_STRING( own );

	ALERT( at_warning, "%s is missing, %s is used\n", own, fallback );
	return MAKE_STRING( fallback );
}

class CKate : public CBarney
{
	DECLARE_CLASS( CKate, CBarney );
public:
	void Precache( void )
	{
		if( !pev->model )
			pev->model = ModelOr( "models/kate.mdl", "models/barney.mdl" );
		BaseClass::Precache();
		PrecacheSoundScript( SOUND_PAIN );
		PrecacheSoundScript( SOUND_DIE );
		PrecacheSoundScript( SOUND_FIRE );
		PrecacheSoundScript( SOUND_KICK );
		PrecacheSoundScript( SOUND_PUNCH );
	}

	void Spawn( void )
	{
		const float health = pev->health;

		BaseClass::Spawn();

		if( !health )
		{
			const float own = GetSkillValue( "kate_health" );
			pev->health = own > 0.0f ? own : GetSkillValue( "barney_health" );
			pev->max_health = pev->health;
		}
	}

	const char *SpeechPrefix( void ) { return "KA"; }

	void TalkInit( void )
	{
		BaseClass::TalkInit();

		if( m_iszSpeakAs )
			return;

		m_szGrp[TLK_ANSWER] = "KA_ANSWER";
		m_szGrp[TLK_QUESTION] = "KA_QUESTION";
		m_szGrp[TLK_IDLE] = "KA_IDLE";
		m_szGrp[TLK_STARE] = "KA_STARE";
		m_szGrp[TLK_USE] = "KA_OK";
		m_szGrp[TLK_UNUSE] = "KA_WAIT";
		m_szGrp[TLK_DECLINE] = "KA_POK";
		m_szGrp[TLK_STOP] = "KA_STOP";
		m_szGrp[TLK_NOSHOOT] = "KA_SCARED";
		m_szGrp[TLK_HELLO] = "KA_HELLO";
		m_szGrp[TLK_PHELLO] = "KA_PHELLO";
		m_szGrp[TLK_PIDLE] = "KA_PIDLE";
		m_szGrp[TLK_PQUESTION] = "KA_PQUEST";
		m_szGrp[TLK_SMELL] = "KA_SMELL";
		m_szGrp[TLK_WOUND] = "KA_WOUND";
		m_szGrp[TLK_MORTAL] = "KA_MORTAL";
		m_szGrp[TLK_PLHURT1] = "!KA_CUREA";
		m_szGrp[TLK_PLHURT2] = "!KA_CUREB";
		m_szGrp[TLK_PLHURT3] = "!KA_CUREC";
	}

	int SequenceForActivity( Activity activity )
	{
		const bool limps = pev->health <= Q_min( pev->max_health * 0.5f, KATE_LIMP_HEALTH );
		int sequence = ACTIVITY_NOT_AVAILABLE;

		if( limps && activity == ACT_RUN )
			sequence = LookupActivity( ACT_RUN_HURT );
		else if( limps && activity == ACT_WALK )
			sequence = LookupActivity( ACT_WALK_HURT );
		else if( activity == ACT_MELEE_ATTACK1 )
		{
			// one kick, or a row of hits that ends with a kick
			const bool row = RANDOM_LONG( 0, 2 ) == 0;
			m_iCombatState = row ? 0 : -1;
			sequence = LookupSequence( row ? "karate_bighit" : "karate_hit" );
		}

		return sequence != ACTIVITY_NOT_AVAILABLE ? sequence : BaseClass::SequenceForActivity( activity );
	}

	void HandleAnimEvent( MonsterEvent_t *pEvent )
	{
		switch( pEvent->event )
		{
		case BARNEY_AE_SHOOT:
			BarneyFirePistol( "Kate.FirePistol" );
			break;
		case KATE_AE_KICK:
			Kick();
			break;
		default:
			BaseClass::HandleAnimEvent( pEvent );
			break;
		}
	}

	void PainSound( void )
	{
		if( gpGlobals->time < m_painTime )
			return;

		m_painTime = gpGlobals->time + RANDOM_FLOAT( 0.5f, 0.75f );
		EmitSoundScript( "Kate.Pain", GetVoice( ));
	}

	void DeathSound( void ) { EmitSoundScript( "Kate.Die", GetVoice( )); }

	DECLARE_DATADESC();

private:
	void Kick( void )
	{
		CBaseEntity *pHurt = CheckTraceHullAttack( 70.0f, GetSkillValue( "hgrunt_kick" ), DMG_CLUB );
		if( !pHurt || IRelationship( pHurt ) == R_AL )
			return;

		UTIL_MakeVectors( GetAbsAngles( ));
		pHurt->pev->punchangle.x = 5;
		pHurt->SetAbsVelocity( pHurt->GetAbsVelocity() - gpGlobals->v_forward * 100.0f + gpGlobals->v_up * 50.0f );

		if( m_iCombatState >= 0 && ++m_iCombatState != 3 )
			EmitSoundScript( "Kate.Punch" );
		else
			EmitSoundScript( "Kate.Kick" );
	}

	int m_iCombatState = -1;	// hits of the running row, -1: a single kick
};

LINK_ENTITY_TO_CLASS( monster_kate, CKate );

BEGIN_DATADESC( CKate )
	DEFINE_FIELD( m_iCombatState, FIELD_INTEGER ),
END_DATADESC()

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
// The people of Azure Sheep: Gordon, a guard in a suit and Adrian, who are guards of their own kind, and the workers,
// who behave like scientists. Ported from Azure Sheep.

#include "barney.h"
#include "scientist.h"
#include "entity_sounds.h"
#include "skill_values.h"
#include "filesystem_utils.h"

static string_t ModelOr( const char *own, const char *fallback )
{
	if( fs::FileExists( own ))
		return MAKE_STRING( own );

	ALERT( at_warning, "%s is missing, %s is used\n", own, fallback );
	return MAKE_STRING( fallback );
}

// what one kind of guard differs in from Barney
struct guard_kind_t
{
	const char *model;
	const char *health;	// skill value
	const char *voice;	// prefix of the sentence groups
	sound_script_default_t pain, die, fire;
};

static const guard_kind_t GORDON = { "models/freeman.mdl", "gordon_health", "GO",
	{ "Gordon.Pain", CHAN_VOICE, { "gordon/go_pain1.wav", "gordon/go_pain2.wav", "gordon/go_pain3.wav" } },
	{ "Gordon.Die", CHAN_VOICE, { "gordon/go_die1.wav", "gordon/go_die2.wav", "gordon/go_die3.wav" } },
	{ "Gordon.FirePistol", CHAN_WEAPON, { "gordon/go_attack2.wav" } } };

static const guard_kind_t ADRIAN = { "models/adrian.mdl", "adrian_health", "GO",
	{ "Adrian.Pain", CHAN_VOICE, { "gordon/go_pain1.wav", "gordon/go_pain2.wav", "gordon/go_pain3.wav" } },
	{ "Adrian.Die", CHAN_VOICE, { "gordon/go_die1.wav", "gordon/go_die2.wav", "gordon/go_die3.wav" } },
	{ "Adrian.FirePistol", CHAN_WEAPON, { "gordon/go_attack2.wav" } } };

static const guard_kind_t HEVBARN = { "models/hev_barney.mdl", "hevbarn_health", "BA",
	{ "HevBarney.Pain", CHAN_VOICE, { "barney/ba_pain1.wav", "barney/ba_pain2.wav", "barney/ba_pain3.wav" } },
	{ "HevBarney.Die", CHAN_VOICE, { "barney/ba_die1.wav", "barney/ba_die2.wav", "barney/ba_die3.wav" } },
	{ "HevBarney.FirePistol", CHAN_WEAPON, { "barney/ba_attack2.wav" } } };

class CAsheepGuard : public CBarney
{
	DECLARE_CLASS( CAsheepGuard, CBarney );
public:
	virtual const guard_kind_t &Kind( void ) const = 0;

	void Precache( void ) override
	{
		if( !pev->model )
			pev->model = ModelOr( Kind().model, "models/barney.mdl" );
		BaseClass::Precache();
		PrecacheSoundScript( Kind().pain );
		PrecacheSoundScript( Kind().die );
		PrecacheSoundScript( Kind().fire );
	}

	void Spawn( void ) override
	{
		if( !pev->health )
			pev->health = GetSkillValue( Kind().health );
		BaseClass::Spawn();
	}

	const char *SpeechPrefix( void ) override { return Kind().voice; }

	void TalkInit( void ) override
	{
		BaseClass::TalkInit();

		if( m_iszSpeakAs || !FStrEq( Kind().voice, "GO" ))
			return;

		m_szGrp[TLK_ANSWER] = "GO_ANSWER";
		m_szGrp[TLK_QUESTION] = "GO_QUESTION";
		m_szGrp[TLK_IDLE] = "GO_IDLE";
		m_szGrp[TLK_STARE] = "GO_STARE";
		m_szGrp[TLK_USE] = "GO_OK";
		m_szGrp[TLK_UNUSE] = "GO_WAIT";
		m_szGrp[TLK_DECLINE] = "GO_POK";
		m_szGrp[TLK_STOP] = "GO_STOP";
		m_szGrp[TLK_NOSHOOT] = "GO_SCARED";
		m_szGrp[TLK_HELLO] = "GO_HELLO";
		m_szGrp[TLK_PHELLO] = NULL;
		m_szGrp[TLK_PIDLE] = NULL;
		m_szGrp[TLK_PQUESTION] = "GO_PQUEST";
		m_szGrp[TLK_SMELL] = "GO_SMELL";
		m_szGrp[TLK_WOUND] = "GO_WOUND";
		m_szGrp[TLK_MORTAL] = "GO_MORTAL";
		m_szGrp[TLK_PLHURT1] = "!GO_CUREA";
		m_szGrp[TLK_PLHURT2] = "!GO_CUREB";
		m_szGrp[TLK_PLHURT3] = "!GO_CUREC";
	}

	void HandleAnimEvent( MonsterEvent_t *pEvent ) override
	{
		if( pEvent->event == BARNEY_AE_SHOOT )
			BarneyFirePistol( Kind().fire.name );
		else
			BaseClass::HandleAnimEvent( pEvent );
	}

	void PainSound( void ) override
	{
		if( gpGlobals->time < m_painTime )
			return;

		m_painTime = gpGlobals->time + RANDOM_FLOAT( 0.5f, 0.75f );
		EmitSoundScript( Kind().pain.name, GetVoice( ));
	}

	void DeathSound( void ) override { EmitSoundScript( Kind().die.name, GetVoice( )); }
};

class CGordon : public CAsheepGuard
{
public:
	const guard_kind_t &Kind( void ) const override { return GORDON; }
};

LINK_ENTITY_TO_CLASS( monster_gordon, CGordon );

class CHevBarney : public CAsheepGuard
{
public:
	const guard_kind_t &Kind( void ) const override { return HEVBARN; }
};

LINK_ENTITY_TO_CLASS( monster_hevbarn, CHevBarney );

static const sound_script_default_t SOUND_KICK_HIT = { "Adrian.KickHit", CHAN_WEAPON, { "common/kick.wav" } };
static const sound_script_default_t SOUND_KICK_MISS = { "Adrian.KickMiss", CHAN_WEAPON, { "zombie/claw_miss1.wav" } };

// kicks whoever comes close and does not shoot at the soldiers
constexpr int ADRIAN_AE_KICK = 6;

class CAdrian : public CAsheepGuard
{
	DECLARE_CLASS( CAdrian, CAsheepGuard );
public:
	const guard_kind_t &Kind( void ) const override { return ADRIAN; }

	void Spawn( void ) override
	{
		BaseClass::Spawn();
		m_afCapability |= bits_CAP_MELEE_ATTACK1;
	}

	int IRelationship( CBaseEntity *pTarget ) override
	{
		if( FClassnameIs( pTarget->pev, "monster_human_grunt" ))
			return R_AL;
		return BaseClass::IRelationship( pTarget );
	}

	void HandleAnimEvent( MonsterEvent_t *pEvent ) override
	{
		if( pEvent->event != ADRIAN_AE_KICK )
		{
			BaseClass::HandleAnimEvent( pEvent );
			return;
		}

		CBaseEntity *pHurt = CheckTraceHullAttack( 70, GetSkillValue( "adrian_kick" ), DMG_CLUB );
		if( pHurt )
		{
			pHurt->pev->punchangle.x = 5;
			EmitSoundScript( SOUND_KICK_HIT.name );
		}
		else EmitSoundScript( SOUND_KICK_MISS.name );
	}
};

LINK_ENTITY_TO_CLASS( monster_adrian, CAdrian );

class CWorker : public CScientist
{
	DECLARE_CLASS( CWorker, CScientist );
public:
	void Precache( void ) override
	{
		if( !pev->model )
			pev->model = ModelOr( "models/gus.mdl", "models/scientist.mdl" );
		BaseClass::Precache();
	}

	void Spawn( void ) override
	{
		if( pev->body == -1 )
			pev->body = 0;
		if( !pev->health )
			pev->health = GetSkillValue( "worker_health" );
		BaseClass::Spawn();
	}

	void TalkInit( void ) override
	{
		BaseClass::TalkInit();
		m_voicePitch = 90;
	}
};

LINK_ENTITY_TO_CLASS( monster_worker, CWorker );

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
// monster_wheelchair: Dr. Keller in the wheelchair. He does not heal. Ported from halflife-featureful.

#include "scientist.h"
#include "entity_sounds.h"
#include "skill_values.h"
#include "filesystem_utils.h"

static const sound_script_default_t SOUND_PAIN = { "Keller.Pain", CHAN_VOICE,
	{ "keller/dk_pain1.wav", "keller/dk_pain2.wav", "keller/dk_pain3.wav", "keller/dk_pain4.wav", "keller/dk_pain5.wav", "keller/dk_pain6.wav", "keller/dk_pain7.wav" } };
static const sound_script_default_t SOUND_DIE = { "Keller.Die", CHAN_VOICE,
	{ "keller/dk_die1.wav", "keller/dk_die2.wav", "keller/dk_die3.wav", "keller/dk_die4.wav", "keller/dk_die5.wav", "keller/dk_die6.wav", "keller/dk_die7.wav" } };

static string_t ModelOr( const char *own, const char *fallback )
{
	if( fs::FileExists( own ))
		return MAKE_STRING( own );

	ALERT( at_warning, "%s is missing, %s is used\n", own, fallback );
	return MAKE_STRING( fallback );
}

class CKeller : public CScientist
{
	DECLARE_CLASS( CKeller, CScientist );
public:
	void Precache( void )
	{
		if( !pev->model )
			pev->model = ModelOr( "models/wheelchair_sci.mdl", "models/scientist.mdl" );
		BaseClass::Precache();
		PrecacheSoundScript( SOUND_PAIN );
		PrecacheSoundScript( "Keller.Die", SOUND_DIE );
		// played by the animations of the model
		PRECACHE_SOUND( "wheelchair/wheelchair_jog.wav" );
		PRECACHE_SOUND( "wheelchair/wheelchair_walk.wav" );
	}

	void Spawn( void )
	{
		const float health = pev->health;

		if( pev->body == -1 )
			pev->body = 0;
		BaseClass::Spawn();

		if( !health )
			pev->health = pev->max_health = GetSkillValue( "scientist_health" ) * 2.0f;
	}

	void TalkInit( void )
	{
		BaseClass::TalkInit();
		m_voicePitch = 100;

		if( m_iszSpeakAs )
			return;

		m_szGrp[TLK_ANSWER] = "DK_ANSWER";
		m_szGrp[TLK_QUESTION] = "DK_QUESTION";
		m_szGrp[TLK_IDLE] = "DK_IDLE";
		m_szGrp[TLK_STARE] = "DK_STARE";
		m_szGrp[TLK_USE] = "DK_OK";
		m_szGrp[TLK_UNUSE] = "DK_WAIT";
		m_szGrp[TLK_DECLINE] = "DK_POK";
		m_szGrp[TLK_STOP] = "DK_STOP";
		m_szGrp[TLK_NOSHOOT] = "DK_SCARED";
		m_szGrp[TLK_HELLO] = "DK_HELLO";
		m_szGrp[TLK_PHELLO] = "DK_PHELLO";
		m_szGrp[TLK_PIDLE] = "DK_PIDLE";
		m_szGrp[TLK_PQUESTION] = "DK_PQUEST";
		m_szGrp[TLK_SMELL] = "DK_SMELL";
		m_szGrp[TLK_WOUND] = "DK_WOUND";
		m_szGrp[TLK_MORTAL] = "DK_MORTAL";
		m_szGrp[TLK_PLHURT1] = "!DK_CUREA";
		m_szGrp[TLK_PLHURT2] = "!DK_CUREB";
		m_szGrp[TLK_PLHURT3] = "!DK_CUREC";
	}

	BOOL CanHeal( void ) { return FALSE; }
	bool HasNeedle( void ) const override { return false; }

	void PainSound( void )
	{
		if( gpGlobals->time < m_ownPainTime )
			return;

		m_ownPainTime = gpGlobals->time + RANDOM_FLOAT( 0.5f, 0.75f );
		EmitSoundScript( "Keller.Pain", GetVoice( ));
	}

	void DeathSound( void ) { EmitSoundScript( "Keller.Die", GetVoice( )); }

private:
	float m_ownPainTime = 0.0f;	// not saved, only keeps the cries apart
};

LINK_ENTITY_TO_CLASS( monster_wheelchair, CKeller );

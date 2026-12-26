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
// monster_rosenberg: Dr. Rosenberg, a scientist with his own voice and twice the health.
// Ported from halflife-featureful.

#include "scientist.h"
#include "entity_sounds.h"
#include "skill_values.h"
#include "filesystem_utils.h"

static const sound_script_default_t SOUND_PAIN = { "Rosenberg.Pain", CHAN_VOICE,
	{ "rosenberg/ro_pain0.wav", "rosenberg/ro_pain1.wav", "rosenberg/ro_pain2.wav", "rosenberg/ro_pain3.wav", "rosenberg/ro_pain4.wav", "rosenberg/ro_pain5.wav", "rosenberg/ro_pain6.wav", "rosenberg/ro_pain7.wav" } };
#define SOUND_DIE SOUND_PAIN

static string_t ModelOr( const char *own, const char *fallback )
{
	if( fs::FileExists( own ))
		return MAKE_STRING( own );

	ALERT( at_warning, "%s is missing, %s is used\n", own, fallback );
	return MAKE_STRING( fallback );
}

class CRosenberg : public CScientist
{
	DECLARE_CLASS( CRosenberg, CScientist );
public:
	void Precache( void )
	{
		if( !pev->model )
			pev->model = ModelOr( "models/scientist_rosenberg.mdl", "models/scientist.mdl" );
		BaseClass::Precache();
		PrecacheSoundScript( SOUND_PAIN );
		PrecacheSoundScript( "Rosenberg.Die", SOUND_DIE );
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

		m_szGrp[TLK_ANSWER] = "RO_ANSWER";
		m_szGrp[TLK_QUESTION] = "RO_QUESTION";
		m_szGrp[TLK_IDLE] = "RO_IDLE";
		m_szGrp[TLK_STARE] = "RO_STARE";
		m_szGrp[TLK_USE] = "RO_OK";
		m_szGrp[TLK_UNUSE] = "RO_WAIT";
		m_szGrp[TLK_DECLINE] = "RO_POK";
		m_szGrp[TLK_STOP] = "RO_STOP";
		m_szGrp[TLK_NOSHOOT] = "RO_SCARED";
		m_szGrp[TLK_HELLO] = "RO_HELLO";
		m_szGrp[TLK_PHELLO] = "RO_PHELLO";
		m_szGrp[TLK_PIDLE] = "RO_PIDLE";
		m_szGrp[TLK_PQUESTION] = "RO_PQUEST";
		m_szGrp[TLK_SMELL] = "RO_SMELL";
		m_szGrp[TLK_WOUND] = "RO_WOUND";
		m_szGrp[TLK_MORTAL] = "RO_MORTAL";
		m_szGrp[TLK_PLHURT1] = "!RO_CUREA";
		m_szGrp[TLK_PLHURT2] = "!RO_CUREB";
		m_szGrp[TLK_PLHURT3] = "!RO_CUREC";
	}

	void PainSound( void )
	{
		if( gpGlobals->time < m_ownPainTime )
			return;

		m_ownPainTime = gpGlobals->time + RANDOM_FLOAT( 0.5f, 0.75f );
		EmitSoundScript( "Rosenberg.Pain", GetVoice( ));
	}

	void DeathSound( void ) { EmitSoundScript( "Rosenberg.Die", GetVoice( )); }

private:
	float m_ownPainTime = 0.0f;	// not saved, only keeps the cries apart
};

LINK_ENTITY_TO_CLASS( monster_rosenberg, CRosenberg );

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
// monster_barniel: a guard with a face and a voice of his own. Ported from halflife-featureful.

#include "barney.h"
#include "entity_sounds.h"
#include "filesystem_utils.h"

static const sound_script_default_t SOUND_PAIN = { "Barniel.Pain", CHAN_VOICE, { "barniel/bn_pain1.wav" } };
static const sound_script_default_t SOUND_DIE = { "Barniel.Die", CHAN_VOICE, { "barniel/bn_die1.wav" } };
static const sound_script_default_t SOUND_FIRE = { "Barniel.FirePistol", CHAN_WEAPON, { "barniel/bn_attack2.wav" } };

static string_t ModelOr( const char *own, const char *fallback )
{
	if( fs::FileExists( own ))
		return MAKE_STRING( own );

	ALERT( at_warning, "%s is missing, %s is used\n", own, fallback );
	return MAKE_STRING( fallback );
}

class CBarniel : public CBarney
{
	DECLARE_CLASS( CBarniel, CBarney );
public:
	void Precache( void )
	{
		if( !pev->model )
			pev->model = ModelOr( "models/barniel.mdl", "models/barney.mdl" );
		BaseClass::Precache();
		PrecacheSoundScript( SOUND_PAIN );
		PrecacheSoundScript( SOUND_DIE );
		PrecacheSoundScript( SOUND_FIRE );
	}

	const char *SpeechPrefix( void ) { return "BN"; }

	void TalkInit( void )
	{
		BaseClass::TalkInit();

		if( m_iszSpeakAs )
			return;

		m_szGrp[TLK_ANSWER] = "BN_ANSWER";
		m_szGrp[TLK_QUESTION] = "BN_QUESTION";
		m_szGrp[TLK_IDLE] = "BN_IDLE";
		m_szGrp[TLK_STARE] = "BN_STARE";
		m_szGrp[TLK_USE] = "BN_OK";
		m_szGrp[TLK_UNUSE] = "BN_WAIT";
		m_szGrp[TLK_DECLINE] = "BN_POK";
		m_szGrp[TLK_STOP] = "BN_STOP";
		m_szGrp[TLK_NOSHOOT] = "BN_SCARED";
		m_szGrp[TLK_HELLO] = "BN_HELLO";
		m_szGrp[TLK_PHELLO] = "BN_PHELLO";
		m_szGrp[TLK_PIDLE] = "BN_PIDLE";
		m_szGrp[TLK_PQUESTION] = "BN_PQUEST";
		m_szGrp[TLK_SMELL] = "BN_SMELL";
		m_szGrp[TLK_WOUND] = "BN_WOUND";
		m_szGrp[TLK_MORTAL] = "BN_MORTAL";
		m_szGrp[TLK_PLHURT1] = "!BN_CUREA";
		m_szGrp[TLK_PLHURT2] = "!BN_CUREB";
		m_szGrp[TLK_PLHURT3] = "!BN_CUREC";
	}

	void HandleAnimEvent( MonsterEvent_t *pEvent )
	{
		if( pEvent->event == BARNEY_AE_SHOOT )
			BarneyFirePistol( "Barniel.FirePistol" );
		else
			BaseClass::HandleAnimEvent( pEvent );
	}

	void PainSound( void )
	{
		if( gpGlobals->time < m_painTime )
			return;

		m_painTime = gpGlobals->time + RANDOM_FLOAT( 0.5f, 0.75f );
		EmitSoundScript( "Barniel.Pain", GetVoice( ));
	}

	void DeathSound( void ) { EmitSoundScript( "Barniel.Die", GetVoice( )); }
};

LINK_ENTITY_TO_CLASS( monster_barniel, CBarniel );

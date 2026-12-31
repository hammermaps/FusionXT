/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "talkmonster.h"
#include "player.h"
#include "dialogues.h"
#include "user_messages.h"
#include "gamerules.h"
#include "coop.h"

#define SF_DIALOGUE_REPEATABLE	BIT( 0 )

#define DIALOGUE_HEARING	1024.0f
#define DIALOGUE_FIGHT	1536.0f

// someone near this player has an enemy
static bool Dialogue_FightingAround( CBaseEntity *player )
{
	CBaseEntity *other = NULL;
	while( player && ( other = UTIL_FindEntityInSphere( other, player->GetAbsOrigin(), DIALOGUE_FIGHT )) != NULL )
	{
		CBaseMonster *monster = other->MyMonsterPointer();
		if( monster && !monster->IsPlayer() && monster->IsAlive() && monster->m_MonsterState == MONSTERSTATE_COMBAT
			&& monster->m_hEnemy != NULL && monster->m_hEnemy->IsAlive( ))
			return true;
	}
	return false;
}

static bool Dialogue_Fighting( void )
{
	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		if( Dialogue_FightingAround( UTIL_PlayerByIndex( i )))
			return true;
	}
	return false;
}

// speaks a dialogue of dialogues.json, line by line
class CGameDialogue : public CPointEntity
{
	DECLARE_CLASS( CGameDialogue, CPointEntity );
public:
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override;
	void TalkThink( void );

	DECLARE_DATADESC();

private:
	void Finish( bool complete );
	bool Speak( const dialogue_line_t &line );	// false: the speaker cannot
	bool OthersTalk( void );

	int	m_iLine;
	bool	m_bActive;	// started and not finished
	bool	m_bTalking;	// has the word, others wait
	bool	m_bInterrupted;
};

LINK_ENTITY_TO_CLASS( game_dialogue, CGameDialogue );

BEGIN_DATADESC( CGameDialogue )
	DEFINE_FIELD( m_iLine, FIELD_INTEGER ),
	DEFINE_FIELD( m_bActive, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bTalking, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bInterrupted, FIELD_BOOLEAN ),
	DEFINE_FUNCTION( TalkThink ),
END_DATADESC()

static void SendDialogue( const dialogue_speaker_t *speaker, const char *name, const char *text, float time,
	CBaseEntity *only = NULL )
{
	MESSAGE_BEGIN( only ? MSG_ONE : MSG_ALL, gmsgDialogue, NULL, only ? only->edict() : NULL );
		WRITE_BYTE( speaker && speaker->radio );	// 2 is a notice, see hud_notice.cpp
		for( int i = 0; i < 3; i++ )
			WRITE_BYTE( speaker && speaker->hasColor ? speaker->color[i] : 0 );
		WRITE_STRING( name );
		WRITE_STRING( text );
		WRITE_SHORT( (int)( time * 10.0f ));
		WRITE_STRING( speaker ? speaker->video.c_str() : "" );
	MESSAGE_END();
}

void CGameDialogue::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if( useType == USE_OFF )
	{
		if( m_bActive )
		{
			SendDialogue( NULL, "", "", 0.0f );
			Finish( false );
		}
		return;
	}
	if( m_bActive )
		return;
	if( !Dialogues().Find( STRING( pev->netname )))
	{
		ALERT( at_warning, "%s \"%s\": no dialogue \"%s\"\n", GetClassname(), GetTargetname(), STRING( pev->netname ));
		return;
	}
	m_bActive = true;
	m_bTalking = m_bInterrupted = false;
	m_iLine = 0;
	SetThink( &CGameDialogue::TalkThink );
	SetNextThink( 0.1f );
}

bool CGameDialogue::OthersTalk( void )
{
	CBaseEntity *other = NULL;
	while(( other = UTIL_FindEntityByClassname( other, "game_dialogue" )) != NULL )
	{
		if( other != this && static_cast<CGameDialogue *>( other )->m_bTalking )
			return true;
	}
	return false;
}

void CGameDialogue::Finish( bool complete )
{
	m_bActive = m_bTalking = false;
	SetThink( NULL );
	if( complete )
		SUB_UseTargets( this, USE_TOGGLE, 0 );
	if( !FBitSet( pev->spawnflags, SF_DIALOGUE_REPEATABLE ))
		UTIL_Remove( this );
}

bool CGameDialogue::Speak( const dialogue_line_t &line )
{
	const dialogue_speaker_t *speaker = Dialogues().FindSpeaker( line.speaker );
	CBaseEntity *voice = NULL;
	if( speaker && !speaker->entity.empty( ))
	{
		voice = UTIL_FindEntityByTargetname( NULL, speaker->entity.c_str( ));
		CBaseMonster *monster = voice ? voice->MyMonsterPointer() : NULL;
		CTalkMonster *talk = monster ? monster->MyTalkMonsterPointer() : NULL;
		if( !voice || ( monster && !monster->IsAlive( )) || ( talk && talk->IsDown( )))
			return false;
	}

	const float time = CDialogueSet::LineTime( line );
	const bool radio = speaker && speaker->radio;
	// each player of a cooperative game hears the radio at their own place
	const bool coop = g_pGameRules->IsCoOp();
	for( int i = 1; i <= ( coop ? gpGlobals->maxClients : 1 ); i++ )
	{
		CBasePlayer *player = (CBasePlayer *)UTIL_PlayerByIndex( i );
		const char *ring = Dialogues().RadioSound().c_str();

		if( radio && player && *ring )
		{
			if( coop )
				Coop_PlayLocalSound( player, ring, 0.6f );
			else EMIT_SOUND( player->edict(), CHAN_ITEM, ring, 0.6f, ATTN_NORM );
		}
		if( !line.sound.empty() && player && ( radio || !voice ))
		{
			if( coop )
				Coop_PlayLocalSound( player, line.sound.c_str(), VOL_NORM );
			else EMIT_SOUND( player->edict(), CHAN_STATIC, line.sound.c_str(), VOL_NORM, ATTN_NORM );
		}

		// too far away to be heard
		if(( coop && !player ) || ( !radio && voice && player && ( voice->GetAbsOrigin() - player->GetAbsOrigin( )).Length() > DIALOGUE_HEARING ))
			continue;
		SendDialogue( speaker, speaker ? speaker->name.c_str() : line.speaker.c_str(), line.text.c_str(), time, coop ? player : NULL );
	}
	// the voice of someone in the room is heard by whoever is near
	if( !line.sound.empty() && !radio && voice )
		EMIT_SOUND( voice->edict(), CHAN_VOICE, line.sound.c_str(), VOL_NORM, ATTN_NORM );

	CTalkMonster::g_talkWaitTime = gpGlobals->time + time + line.pause;	// no chatter in between
	if( !line.target.empty( ))
		UTIL_FireTargets( line.target.c_str(), this, this, USE_TOGGLE, 0 );
	return true;
}

void CGameDialogue::TalkThink( void )
{
	const dialogue_t *dialogue = Dialogues().Find( STRING( pev->netname ));
	if( !dialogue )
	{
		Finish( false );
		return;
	}

	if( dialogue->fight != dialogue_fight_t::Talk && Dialogue_Fighting( ))
	{
		if( dialogue->fight == dialogue_fight_t::Stop )
		{
			Finish( false );
			return;
		}
		m_bInterrupted = true;
		SetNextThink( 0.5f );
		return;
	}
	if( m_bInterrupted )
	{
		m_bInterrupted = false;
		SetNextThink( 1.5f );	// a breath after the fight
		return;
	}

	if( !m_bTalking )
	{
		if( OthersTalk( ))
		{
			SetNextThink( 0.5f );
			return;
		}
		m_bTalking = true;
	}

	while( m_iLine < (int)dialogue->lines.size( ))
	{
		const dialogue_line_t &line = dialogue->lines[m_iLine++];
		if( !Speak( line ))
			continue;
		if( m_bActive )	// the target of the line may have stopped it
			SetNextThink( CDialogueSet::LineTime( line ) + line.pause );
		return;
	}
	Finish( true );
}

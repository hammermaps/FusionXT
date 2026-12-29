/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

// ai_team_revive: a teammate goes down instead of dying and waits for the
// medic. It does not think meanwhile, so nothing of its squad or its orders
// gets lost.

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "talkmonster.h"
#include "ai_hybrid.h"
#include "pose_borrow.h"

#define DOWN_TIME		45.0f	// seconds the medic has
#define DOWN_GETUP_TIME		4.0f	// of the borrowed animation
#define DOWN_GIB_HEALTH		-30.0f	// hit harder, nothing is left to revive

// a living medic of the team which may still revive
static bool Team_HasMedic( CTalkMonster *patient )
{
	CBaseEntity *other = NULL;
	while(( other = UTIL_FindEntityByClassname( other, "monster_human_medic_ally" )) != NULL )
	{
		CBaseMonster *monster = other->MyMonsterPointer();
		CTalkMonster *medic = monster ? monster->MyTalkMonsterPointer() : NULL;
		if( medic && medic != patient && medic->IsAlive() && medic->pev->deadflag == DEAD_NO && !medic->IsDown()
			&& medic->IsTeammate() && medic->RevivesLeft() > 0 )
			return true;
	}
	return false;
}

bool CTalkMonster::GoDown( float damage, int damageType )
{
	if( !AI_Setting( AI_EXT_REVIVE ) || pev->deadflag != DEAD_NO || damage < pev->health || pev->health - damage < DOWN_GIB_HEALTH
		|| FBitSet( damageType, DMG_ALWAYSGIB ) || m_MonsterState == MONSTERSTATE_PRONE || m_MonsterState == MONSTERSTATE_SCRIPT
		|| m_pCine || !IsTeammate() || FClassnameIs( pev, "monster_human_medic_ally" ) || !Team_HasMedic( this ))
		return false;

	m_bDown = true;
	m_bRising = false;
	m_flDownUntil = gpGlobals->time + DOWN_TIME;
	pev->health = 1.0f;
	pev->takedamage = DAMAGE_YES;	// only a blast still harms it, see HitWhileDown
	SetBits( pev->flags, FL_NOTARGET );
	StopTalking();
	RouteClear();
	SetAbsVelocity( g_vecZero );
	m_hEnemy = NULL;
	UTIL_SetSize( pev, Vector( -16, -16, 0 ), Vector( 16, 16, 16 ));
	const int sequence = LookupActivity( ACT_DIESIMPLE );
	if( sequence >= 0 )
	{
		pev->sequence = sequence;
		pev->frame = 0;
		ResetSequenceInfo();
	}
	SetUse( NULL );
	SetThink( &CTalkMonster::DownThink );
	pev->nextthink = gpGlobals->time + 0.1f;

	hudtextparms_t text = {};
	text.x = -1.0f;
	text.y = 0.7f;
	text.r1 = 255;
	text.g1 = 160;
	text.fadeinTime = 0.2f;
	text.fadeoutTime = 0.5f;
	text.holdTime = 3.0f;
	text.channel = 2;
	UTIL_HudMessageAll( text, "Teammate down" );
	return true;
}

// lying there, only what tears it apart still counts
void CTalkMonster::HitWhileDown( float damage, int damageType )
{
	if( FBitSet( damageType, DMG_ALWAYSGIB ) || ( FBitSet( damageType, DMG_BLAST ) && damage >= pev->max_health ))
		DieDown( GIB_ALWAYS );
}

void CTalkMonster::DieDown( int gib )
{
	m_bDown = false;
	m_bRising = false;
	pev->framerate = 1.0f;
	pev->iuser1 &= ~CF_BORROW_GETUP;
	pev->takedamage = DAMAGE_AIM;
	pev->health = gib == GIB_ALWAYS ? DOWN_GIB_HEALTH - 1.0f : 0.0f;
	SetThink( &CBaseMonster::CallMonsterThink );
	pev->nextthink = gpGlobals->time + 0.1f;
	Killed( pev, gib );
}

// gets up, the fall backwards
void CTalkMonster::Revive( void )
{
	if( !m_bDown || m_bRising )
		return;
	m_bRising = true;
	m_flDownUntil = gpGlobals->time;	// from now on: when it began to rise
	const int sequence = LookupSequence( "get_up" );
	if( sequence >= 0 )
	{
		pev->sequence = sequence;
		pev->frame = 0;
		ResetSequenceInfo();
	}
	else
	{
		pev->iuser1 |= CF_BORROW_GETUP;
		pev->frame = 0;
		pev->framerate = 0.0f;
	}
}

void CTalkMonster::StandUp( void )
{
	m_bDown = false;
	m_bRising = false;
	pev->framerate = 1.0f;
	pev->iuser1 &= ~CF_BORROW_GETUP;
	pev->health = pev->max_health * 0.5f;
	pev->takedamage = DAMAGE_AIM;
	ClearBits( pev->flags, FL_NOTARGET );
	UTIL_SetSize( pev, Vector( -16, -16, 0 ), Vector( 16, 16, 72 ));
	m_bTrailDucked = false;
	m_Activity = ACT_RESET;
	m_IdealActivity = ACT_IDLE;
	m_IdealMonsterState = MONSTERSTATE_ALERT;
	ClearSchedule();
	SetUse( &CTalkMonster::FollowerUse );
	SetThink( &CBaseMonster::CallMonsterThink );
	pev->nextthink = gpGlobals->time + 0.1f;
}

void CTalkMonster::DownThink( void )
{
	pev->nextthink = gpGlobals->time + 0.1f;

	if( m_bRising && FBitSet( pev->iuser1, CF_BORROW_GETUP ))
	{
		// the borrowed animation is driven by hand
		const float done = ( gpGlobals->time - m_flDownUntil ) / DOWN_GETUP_TIME;
		pev->frame = Q_min( done, 1.0f ) * 255.0f;
		pev->nextthink = gpGlobals->time + 0.05f;
		if( done >= 1.0f )
			StandUp();
		return;
	}
	StudioFrameAdvance();

	if( m_bRising )
	{
		if( m_fSequenceFinished )
			StandUp();
		return;
	}

	// who has an animation for lying wounded uses it after the fall
	if( m_fSequenceFinished )
	{
		const int wounded = LookupSequence( "wounded" );
		if( wounded >= 0 && pev->sequence != wounded )
		{
			pev->sequence = wounded;
			pev->frame = 0;
			ResetSequenceInfo();
		}
	}

	if( gpGlobals->time < m_flDownUntil && Team_HasMedic( this ))
		return;

	DieDown( GIB_NEVER );	// nobody comes: it dies after all
}

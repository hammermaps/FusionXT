/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "user_messages.h"
#include "ai_hybrid.h"

// ai_stamina: running and jumping cost breath, without it the player only walks
#define STAMINA_RUN_SPEED	220.0f	// faster than this is running
#define STAMINA_TIRED_SPEED	150.0f	// the most of an exhausted player
#define STAMINA_RECOVERED	30.0f	// runs again from here
#define STAMINA_RUN_COST	6.0f	// per second, about 17 seconds of running
#define STAMINA_JUMP_COST	7.0f
#define STAMINA_REST_DELAY	1.0f	// before it comes back
#define STAMINA_WALK_GAIN	12.0f	// per second
#define STAMINA_STAND_GAIN	22.0f
#define STAMINA_OFF		255

void CBasePlayer::UpdateStamina( void )
{
	const bool enabled = AI_Setting( AI_EXT_STAMINA ) != 0;
	const float frame = Q_min( gpGlobals->frametime, 0.1f );

	if( !enabled )
	{
		m_flStamina = 100.0f;
	}
	else if( pev->deadflag == DEAD_NO )
	{
		// a train or lift which carries the player is no running
		Vector velocity = pev->velocity;
		if( FBitSet( pev->flags, FL_ONGROUND ) && pev->groundentity )
			velocity -= pev->groundentity->v.velocity;
		const float speed = velocity.Length2D();
		const bool walking = pev->movetype == MOVETYPE_WALK;
		const bool jumped = walking && FBitSet( pev->flags, FL_ONGROUND ) && FBitSet( m_afButtonPressed, IN_JUMP );

		if( walking && speed > STAMINA_RUN_SPEED )
		{
			m_flStamina -= STAMINA_RUN_COST * frame;
			m_flStaminaRest = gpGlobals->time + STAMINA_REST_DELAY;
		}
		if( jumped )
		{
			m_flStamina -= STAMINA_JUMP_COST;
			m_flStaminaRest = gpGlobals->time + STAMINA_REST_DELAY;
		}
		if( gpGlobals->time >= m_flStaminaRest || m_flStaminaRest > gpGlobals->time + STAMINA_REST_DELAY )
			m_flStamina += ( speed < 10.0f ? STAMINA_STAND_GAIN : STAMINA_WALK_GAIN ) * frame;
		m_flStamina = bound( 0.0f, m_flStamina, 100.0f );
	}

	const bool tired = enabled && ( m_flStamina <= 0.0f || ( m_bTired && m_flStamina < STAMINA_RECOVERED ));
	if( tired )
	{
		if( !m_bTired )
			m_flUsualSpeed = pev->maxspeed;
		if( pev->maxspeed <= 0.0f || pev->maxspeed > STAMINA_TIRED_SPEED )
			pev->maxspeed = STAMINA_TIRED_SPEED;
	}
	else if( m_bTired && pev->maxspeed == STAMINA_TIRED_SPEED )
	{
		pev->maxspeed = m_flUsualSpeed;	// unless something else has set it meanwhile
	}
	m_bTired = tired;

	const int value = enabled ? (int)( m_flStamina + 0.5f ) : STAMINA_OFF;
	if( value == m_iStaminaSent || ( gpGlobals->time < m_flNextStaminaSend && gpGlobals->time > m_flNextStaminaSend - 1.0f ))
		return;
	m_iStaminaSent = value;
	m_flNextStaminaSend = gpGlobals->time + 0.1f;
	MESSAGE_BEGIN( MSG_ONE, gmsgStamina, NULL, pev );
		WRITE_BYTE( value );
	MESSAGE_END();
}

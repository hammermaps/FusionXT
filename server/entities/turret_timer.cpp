/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "env_explosion.h"
#include "fx_flags.h"
#include "turret_timer.h"

#define WRECK_TIME	10.0f

class CTurretTimer : public CBaseEntity
{
	DECLARE_CLASS( CTurretTimer, CBaseEntity );
public:
	void Watch( CBaseMonster *turret, float seconds, CBaseEntity *builder );
	bool Belongs( CBaseEntity *builder ) { return !m_bWreck && (CBaseEntity *)m_hBuilder == builder; }
	int Percent( void );
	CBaseEntity *Turret( void ) { return m_hTurret; }
	void EXPORT TimerThink( void );

	DECLARE_DATADESC();

private:
	EHANDLE	m_hTurret;
	EHANDLE	m_hBuilder;
	float	m_flEnd;
	float	m_flSeconds;
	bool	m_bWreck;
};

LINK_ENTITY_TO_CLASS( turret_timer, CTurretTimer );

BEGIN_DATADESC( CTurretTimer )
	DEFINE_FIELD( m_hTurret, FIELD_EHANDLE ),
	DEFINE_FIELD( m_hBuilder, FIELD_EHANDLE ),
	DEFINE_FIELD( m_flEnd, FIELD_TIME ),
	DEFINE_FIELD( m_flSeconds, FIELD_FLOAT ),
	DEFINE_FIELD( m_bWreck, FIELD_BOOLEAN ),
	DEFINE_FUNCTION( TimerThink ),
END_DATADESC()

// 0: gone
int CTurretTimer::Percent( void )
{
	CBaseEntity *turret = m_hTurret;
	if( !turret || turret->pev->deadflag != DEAD_NO || turret->pev->health <= 0.0f )
		return 0;
	if( m_flSeconds <= 0.0f )
		return 100;	// it stays
	return bound( 1, (int)(( m_flEnd - gpGlobals->time ) / m_flSeconds * 100.0f + 0.5f ), 100 );
}

void CTurretTimer::Watch( CBaseMonster *turret, float seconds, CBaseEntity *builder )
{
	m_hBuilder = builder;
	m_hTurret = turret;
	m_flSeconds = seconds;
	m_flEnd = gpGlobals->time + seconds;
	pev->solid = SOLID_NOT;
	pev->effects |= EF_NODRAW;
	if( seconds > 0.0f )
	{
		SetBits( turret->pev->iuser1, CF_LIFEBAR );
		turret->pev->iuser2 = LIFEBAR_FULL;
	}
	SetThink( &CTurretTimer::TimerThink );
	pev->nextthink = gpGlobals->time + 0.2f;
}

void CTurretTimer::TimerThink( void )
{
	CBaseEntity *turret = m_hTurret;
	if( !turret || m_bWreck )
	{
		if( turret )
			UTIL_Remove( turret );
		UTIL_Remove( this );
		return;
	}

	// without a time it only stays in the list of its builder
	const float left = m_flSeconds > 0.0f ? m_flEnd - gpGlobals->time : 1.0f;
	if( turret->pev->deadflag == DEAD_NO && turret->pev->health > 0.0f && left > 0.0f )
	{
		if( m_flSeconds > 0.0f )
			turret->pev->iuser2 = Q_max( (int)( left / m_flSeconds * LIFEBAR_FULL ), 1 );
		pev->nextthink = gpGlobals->time + 0.2f;
		return;
	}

	ClearBits( turret->pev->iuser1, CF_LIFEBAR );
	// time is up: it destroys itself. One shot down by an enemy only loses the bar.
	if( left <= 0.0f && turret->pev->deadflag == DEAD_NO )
	{
		// a show only, it hurts nobody
		ExplosionCreate( turret->GetAbsOrigin() + Vector( 0, 0, 32 ), g_vecZero, turret->edict(), 40, FALSE );
		turret->TakeDamage( pev, pev, 100000.0f, DMG_GENERIC );
	}
	m_bWreck = true;
	pev->nextthink = gpGlobals->time + WRECK_TIME;
}

void TurretTimer_Start( CBaseMonster *turret, float seconds, CBaseEntity *builder )
{
	CTurretTimer *timer = static_cast<CTurretTimer *>( CreateEntityByName( "turret_timer" ));
	if( timer )
		timer->Watch( turret, seconds, builder );
}

std::vector<int> TurretTimer_Left( CBaseEntity *builder )
{
	std::vector<int> left;
	CBaseEntity *entity = NULL;
	while(( entity = UTIL_FindEntityByClassname( entity, "turret_timer" )) != NULL )
	{
		CTurretTimer *timer = static_cast<CTurretTimer *>( entity );
		if( !timer->Belongs( builder ))
			continue;
		const int percent = timer->Percent();
		if( percent > 0 && left.size() < 3 )
			left.push_back( percent );
	}
	return left;
}

CBaseEntity *TurretTimer_Find( CBaseEntity *builder )
{
	CBaseEntity *entity = NULL;
	while(( entity = UTIL_FindEntityByClassname( entity, "turret_timer" )) != NULL )
	{
		CTurretTimer *timer = static_cast<CTurretTimer *>( entity );
		if( timer->Belongs( builder ) && timer->Percent() > 0 )
			return timer->Turret();
	}
	return NULL;
}

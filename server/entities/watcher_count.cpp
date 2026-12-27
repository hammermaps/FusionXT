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
/*
watcher_count.cpp - counts the entities of a name and fires when the number crosses a threshold
The idea and the key names of Spirit of Half-Life are understood too.
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "locus.h"

#define SF_COUNT_FIRE_AT_START	BIT( 0 )	// fire for the state found at the start
#define SF_COUNT_ONLY_ALIVE	BIT( 1 )	// leave corpses and destroyed things out
#define SF_COUNT_START_OFF	BIT( 2 )

class CWatcherCount : public CBaseDelay
{
	DECLARE_CLASS( CWatcherCount, CBaseDelay );
public:
	bool PreKeyValue( const char *key, const char *value ) override;
	void Spawn( void );
	void Think( void );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	int ObjectCaps( void ) { return BaseClass::ObjectCaps() & ~FCAP_ACROSS_TRANSITION; }
	STATE GetState( void ) override { return m_bOn ? STATE_ON : STATE_OFF; }
	bool CalcRatio( CBaseEntity *locus, float *result ) override { *result = m_iCount; return true; }

	DECLARE_DATADESC();

private:
	// the numbers are those of Spirit
	enum { EQUAL = 0, GREATER, LESS, NOT_EQUAL, LESS_EQUAL, GREATER_EQUAL };

	int Count( void ) const;
	bool Matches( int count );
	void Fire( string_t name, USE_TYPE useType );

	string_t	m_iszWatch;
	string_t	m_iszCount;		// a number or anything which gives a ratio
	string_t	m_iszOn, m_iszOff;	// the condition became true / false
	string_t	m_iszState;		// either of them
	string_t	m_iszChange, m_iszUp, m_iszDown;	// the number changed
	int	m_iCompare = -1;	// -1: not set
	int	m_iCount = 0;
	bool	m_bOn = false;
	bool	m_bStarted = false;	// a first count exists
	bool	m_bSpirit = false;	// uses the keys of Spirit
};

LINK_ENTITY_TO_CLASS( watcher_count, CWatcherCount );

BEGIN_DATADESC( CWatcherCount )
	DEFINE_FIELD( m_iszWatch, FIELD_STRING ),
	DEFINE_FIELD( m_iszCount, FIELD_STRING ),
	DEFINE_FIELD( m_iszOn, FIELD_STRING ),
	DEFINE_FIELD( m_iszOff, FIELD_STRING ),
	DEFINE_FIELD( m_iszState, FIELD_STRING ),
	DEFINE_FIELD( m_iszChange, FIELD_STRING ),
	DEFINE_FIELD( m_iszUp, FIELD_STRING ),
	DEFINE_FIELD( m_iszDown, FIELD_STRING ),
	DEFINE_FIELD( m_iCompare, FIELD_INTEGER ),
	DEFINE_FIELD( m_iCount, FIELD_INTEGER ),
	DEFINE_FIELD( m_bOn, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bStarted, FIELD_BOOLEAN ),
END_DATADESC()

// before the engine puts them into entvars: some of the names of Spirit are fields of the engine
bool CWatcherCount::PreKeyValue( const char *key, const char *value )
{
	static const struct { const char *key; string_t CWatcherCount::*field; bool spirit; } keys[] =
	{
		{ "watch", &CWatcherCount::m_iszWatch, false },
		{ "count", &CWatcherCount::m_iszCount, false },
		{ "offtarget", &CWatcherCount::m_iszOff, false },
		{ "changetarget", &CWatcherCount::m_iszChange, false },
		{ "uptarget", &CWatcherCount::m_iszUp, false },
		{ "downtarget", &CWatcherCount::m_iszDown, false },
		{ "noise", &CWatcherCount::m_iszWatch, true },
		{ "impulse", &CWatcherCount::m_iszCount, true },
		{ "netname", &CWatcherCount::m_iszOn, true },
		{ "message", &CWatcherCount::m_iszOff, true },
		{ "noise1", &CWatcherCount::m_iszUp, true },
		{ "noise2", &CWatcherCount::m_iszDown, true },
	};

	for( const auto &entry : keys )
	{
		if( FStrEq( key, entry.key ))
		{
			this->*entry.field = ALLOC_STRING( value );
			m_bSpirit |= entry.spirit;
			return true;
		}
	}

	if( FStrEq( key, "compare" ) || FStrEq( key, "m_iMode" ))
	{
		static const char *names[] = { "=", ">", "<", "!=", "<=", ">=" };
		m_iCompare = Q_isdigit( value ) ? Q_atoi( value ) : -1;
		for( int i = 0; i < 6; i++ )
		{
			if( FStrEq( value, names[i] ))
				m_iCompare = i;
		}
		return true;
	}

	return false;
}

void CWatcherCount::Spawn( void )
{
	pev->solid = SOLID_NOT;
	pev->effects |= EF_NODRAW;

	// Spirit starts with "equal" and fires its "target" on every change of the state
	if( m_iCompare < EQUAL || m_iCompare > GREATER_EQUAL )
		m_iCompare = m_bSpirit ? EQUAL : GREATER_EQUAL;

	if( m_bSpirit )
	{
		m_iszState = pev->target;
		pev->target = iStringNull;
	}

	if( FStringNull( m_iszWatch ))
		ALERT( at_error, "watcher_count \"%s\" has no \"watch\"\n", GetTargetname( ));

	// monsters and others have to spawn first
	if( !FBitSet( pev->spawnflags, SF_COUNT_START_OFF ))
		SetNextThink( 0.5f );
}

void CWatcherCount::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	const bool running = pev->nextthink != 0;

	if( !ShouldToggle( useType, running ))
		return;

	if( running )
	{
		DontThink();
		m_bOn = m_bStarted = false;
	}
	else
	{
		// like multi_watcher: a condition which holds already fires at once
		m_iCount = Count();
		m_bStarted = true;
		SetNextThink( 0.1f );
	}
}

int CWatcherCount::Count( void ) const
{
	int count = 0;
	CBaseEntity *entity = NULL;

	while(( entity = UTIL_FindEntityByTargetname( entity, STRING( m_iszWatch ))) != NULL )
	{
		if( FBitSet( entity->pev->flags, FL_KILLME ))
			continue;

		if( FBitSet( pev->spawnflags, SF_COUNT_ONLY_ALIVE ) && ( entity->pev->deadflag != DEAD_NO || entity->GetState() == STATE_DEAD ))
			continue;
		count++;
	}

	return count;
}

bool CWatcherCount::Matches( int count )
{
	float value = 0.0f;

	if( !FStringNull( m_iszCount ) && !TryCalcLocus_Ratio( this, this, STRING( m_iszCount ), value ))
		return false;

	const int threshold = (int)value;

	switch( m_iCompare )
	{
	case EQUAL: return count == threshold;
	case GREATER: return count > threshold;
	case LESS: return count < threshold;
	case NOT_EQUAL: return count != threshold;
	case LESS_EQUAL: return count <= threshold;
	default: return count >= threshold;
	}
}

void CWatcherCount::Fire( string_t name, USE_TYPE useType )
{
	if( !FStringNull( name ))
		UTIL_FireTargets( STRING( name ), this, this, useType, m_iCount );
}

void CWatcherCount::Think( void )
{
	SetNextThink( 0.1f );

	if( FStringNull( m_iszWatch ))
		return;

	if( IsLockedByMaster( ))
	{
		// locked from the start: what holds on unlocking counts as a change and fires
		if( !m_bStarted )
		{
			m_iCount = Count();
			m_bStarted = true;
		}
		return;
	}

	const int count = Count();
	const bool on = Matches( count );
	const int before = m_iCount;
	const bool wasOn = m_bOn, first = !m_bStarted;

	// the targets see the new values
	m_iCount = count;
	m_bOn = on;
	m_bStarted = true;

	if( first )
	{
		if( !FBitSet( pev->spawnflags, SF_COUNT_FIRE_AT_START ))
			return;
	}
	else if( count != before )
	{
		Fire( m_iszChange, USE_TOGGLE );
		Fire( count > before ? m_iszUp : m_iszDown, USE_TOGGLE );
	}

	if( first || on != wasOn )
	{
		Fire( m_iszState, USE_TOGGLE );
		if( on )
		{
			Fire( m_iszOn, USE_ON );
			Fire( pev->target, USE_ON );
		}
		else Fire( m_iszOff, USE_OFF );
	}
}

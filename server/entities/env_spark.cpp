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

#include "env_spark.h"
#include "key_reader.h"
#include "user_messages.h"

LINK_ENTITY_TO_CLASS( env_spark, CEnvSpark );
LINK_ENTITY_TO_CLASS( env_debris, CEnvSpark );	// the name of Spirit of Half-Life

BEGIN_DATADESC( CEnvSpark )
	DEFINE_FIELD( m_iStreakCount, FIELD_INTEGER ),
	DEFINE_FIELD( m_iStreakVelocity, FIELD_INTEGER ),
	DEFINE_FIELD( m_flSparkDuration, FIELD_FLOAT ),
	DEFINE_FIELD( m_flSparkScaleMin, FIELD_FLOAT ),
	DEFINE_FIELD( m_flSparkScaleMax, FIELD_FLOAT ),
	DEFINE_FIELD( m_flSparkVolume, FIELD_FLOAT ),
	DEFINE_FIELD( m_iSparkSilent, FIELD_INTEGER ),
	DEFINE_FUNCTION( SparkThink ),
	DEFINE_FUNCTION( SparkUse ),
END_DATADESC()

void CEnvSpark::Precache(void)
{
	UTIL_PrecacheSound( "buttons/spark1.wav" );
	UTIL_PrecacheSound( "buttons/spark2.wav" );
	UTIL_PrecacheSound( "buttons/spark3.wav" );
	UTIL_PrecacheSound( "buttons/spark4.wav" );
	UTIL_PrecacheSound( "buttons/spark5.wav" );
	UTIL_PrecacheSound( "buttons/spark6.wav" );
	m_iSparkSprite = PRECACHE_MODEL( pev->model ? STRING( pev->model ) : "sprites/richo1.spr" );
}

void CEnvSpark::KeyValue( KeyValueData *pkvd )
{
	if( FStrEq( pkvd->szKeyName, "MaxDelay" ))
	{
		m_flDelay = Q_atof( KeyNumber( pkvd ));
		pkvd->fHandled = TRUE;	
	}
	else if( ReadKey( pkvd, "streak_count", m_iStreakCount ) || ReadKey( pkvd, "streak_velocity", m_iStreakVelocity )
		|| ReadKey( pkvd, "spark_duration", m_flSparkDuration ) || ReadKey( pkvd, "spark_scale_min", m_flSparkScaleMin )
		|| ReadKey( pkvd, "spark_scale_max", m_flSparkScaleMax ) || ReadKey( pkvd, "spark_volume", m_flSparkVolume )
		|| ReadKey( pkvd, "spark_silent", m_iSparkSilent ))
		return;
	else CBaseEntity :: KeyValue( pkvd );
}

void CEnvSpark :: Spawn(void)
{
	Precache();

	SetThink( NULL );
	SetUse( NULL );

	if( FBitSet( pev->spawnflags, SF_SPARK_TOGGLE ))
	{
		if( FBitSet( pev->spawnflags, SF_SPARK_START_ON ))
			SetThink( &CEnvSpark::SparkThink );	// start sparking

		SetUse( &CEnvSpark::SparkUse );
	}
	else
	{
		SetThink( &CEnvSpark::SparkThink );
	}		

	SetNextThink( 0.1f + RANDOM_FLOAT( 0.0f, 1.5f ));

	if( m_flDelay <= 0 )
		m_flDelay = 1.5f;
	m_iState = STATE_OFF;
}

void CEnvSpark :: SparkThink( void )
{
	MakeSpark();
	SetNextThink( 0.1f + RANDOM_FLOAT( 0.0f, m_flDelay ));
	m_iState = STATE_ON;
}

void CEnvSpark::MakeSpark( void )
{
	const Vector origin = GetAbsOrigin() + pev->size * 0.5f;	// as UTIL_DoSpark

	if( pev->model || m_iStreakCount || m_iStreakVelocity || m_flSparkDuration || m_flSparkScaleMin || m_flSparkScaleMax )
	{
		MESSAGE_BEGIN( MSG_PVS, gmsgSparks, origin );
			WRITE_COORD( origin.x );
			WRITE_COORD( origin.y );
			WRITE_COORD( origin.z );
			WRITE_SHORT( m_iSparkSprite );
			WRITE_BYTE( bound( 0, m_iStreakCount > 0 ? m_iStreakCount : 8, 255 ));
			WRITE_SHORT( m_iStreakVelocity > 0 ? m_iStreakVelocity : 200 );
			WRITE_BYTE( bound( 1, (int)(( m_flSparkDuration > 0.0f ? m_flSparkDuration : 0.1f ) * 50.0f ), 255 ));
			WRITE_BYTE( bound( 1, (int)(( m_flSparkScaleMin > 0.0f ? m_flSparkScaleMin : 0.5f ) * 50.0f ), 255 ));
			WRITE_BYTE( bound( 1, (int)(( m_flSparkScaleMax > 0.0f ? m_flSparkScaleMax : 1.0f ) * 50.0f ), 255 ));
		MESSAGE_END();
	}
	else UTIL_Sparks( origin );

	if( !m_iSparkSilent )
	{
		sound_modifier_t sound;
		if( m_flSparkVolume > 0.0f )
			sound.volumeScale = m_flSparkVolume;
		EmitSoundScript( "DoSpark", sound );
	}
}

void CEnvSpark :: SparkUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	int active = (GetState() == STATE_ON);

	if ( !ShouldToggle( useType, active ) )
		return;

	if ( active )
	{
		m_iState = STATE_OFF;
		SetThink( NULL );
	}
	else
	{
		SetThink( &CEnvSpark::SparkThink );
		SetNextThink( 0.1f + RANDOM_FLOAT( 0.0f, m_flDelay ));
	}
}

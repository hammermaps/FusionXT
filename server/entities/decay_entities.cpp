/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
// Entities of Half-Life: Decay: bit switches, lens flare, note pad and the parts of its puzzles
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "player.h"
#include "beam.h"
#include "entity_sounds.h"
#include "key_reader.h"

// passes on to its target which bit it is: the number is in "skin"
class CTriggerBit : public CBaseDelay
{
	DECLARE_CLASS( CTriggerBit, CBaseDelay );
public:
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override
	{
		SUB_UseTargets( this, USE_TOGGLE, 1.0f );
	}
};

LINK_ENTITY_TO_CLASS( trigger_bit, CTriggerBit );

// flips the bit of the activator and fires when the bits are those of "triggermask"
class CTriggerBitCounter : public CBaseDelay
{
	DECLARE_CLASS( CTriggerBitCounter, CBaseDelay );
public:
	void KeyValue( KeyValueData *pkvd ) override
	{
		if( !ReadKey( pkvd, "triggermask", m_iMask ))
			BaseClass::KeyValue( pkvd );
	}
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override
	{
		const int bit = pActivator ? pActivator->pev->skin : 0;
		if( bit < 1 || bit > 8 )
			return;
		pev->skin ^= 1 << ( bit - 1 );
		if( pev->skin == m_iMask )
			SUB_UseTargets( this, USE_ON, 0.0f );
	}

	DECLARE_DATADESC();

private:
	int	m_iMask = 0;
};

LINK_ENTITY_TO_CLASS( trigger_bit_counter, CTriggerBitCounter );

BEGIN_DATADESC( CTriggerBitCounter )
	DEFINE_KEYFIELD( m_iMask, FIELD_INTEGER, "triggermask" ),
END_DATADESC()

// a glow at its place that is switched by use. The flare sprite of the mod starts with a black frame.
class CEnvLensFlare : public CPointEntity
{
	DECLARE_CLASS( CEnvLensFlare, CPointEntity );
public:
	void Precache( void ) override { PRECACHE_MODEL( "sprites/glow01.spr" ); }
	void Spawn( void ) override
	{
		Precache();
		SET_MODEL( edict(), "sprites/glow01.spr" );
		pev->solid = SOLID_NOT;
		pev->rendermode = kRenderGlow;
		pev->renderfx = kRenderFxNoDissipation;
		pev->renderamt = 255;
		if( !pev->scale )
			pev->scale = 2.0f;
		SetBits( pev->effects, EF_NODRAW );
	}
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override
	{
		if( ShouldToggle( useType, !FBitSet( pev->effects, EF_NODRAW )))
			pev->effects ^= EF_NODRAW;
	}
	STATE GetState( void ) override { return FBitSet( pev->effects, EF_NODRAW ) ? STATE_OFF : STATE_ON; }
};

LINK_ENTITY_TO_CLASS( env_lensflare, CEnvLensFlare );

// a brush that shows its "text" to the player who uses it
class CNotepad : public CBaseDelay
{
	DECLARE_CLASS( CNotepad, CBaseDelay );
public:
	void Spawn( void ) override
	{
		pev->solid = SOLID_BSP;
		pev->movetype = MOVETYPE_PUSH;
		SET_MODEL( edict(), GetModel( ));
	}
	void KeyValue( KeyValueData *pkvd ) override
	{
		if( !ReadStringKey( pkvd, "text", m_iszText ))
			BaseClass::KeyValue( pkvd );
	}
	int ObjectCaps( void ) override { return ( BaseClass::ObjectCaps() & ~FCAP_ACROSS_TRANSITION ) | FCAP_IMPULSE_USE; }
	bool IsUsefulFor( CBasePlayer *pPlayer ) override { return true; }
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override
	{
		if( !pActivator || !pActivator->IsPlayer() || FStringNull( m_iszText ))
			return;
		hudtextparms_t text = {};
		text.x = -1.0f;
		text.y = 0.6f;
		text.r1 = text.r2 = 220;
		text.g1 = text.g2 = 210;
		text.b1 = text.b2 = 160;
		text.a1 = text.a2 = 255;
		text.fadeinTime = 0.2f;
		text.fadeoutTime = 0.5f;
		text.holdTime = 5.0f;
		text.channel = 3;
		UTIL_HudMessage( pActivator, text, STRING( m_iszText ));
		SUB_UseTargets( pActivator, USE_TOGGLE, 0.0f );
	}

	DECLARE_DATADESC();

private:
	string_t	m_iszText = iStringNull;
};

LINK_ENTITY_TO_CLASS( func_notepad, CNotepad );

BEGIN_DATADESC( CNotepad )
	DEFINE_KEYFIELD( m_iszText, FIELD_STRING, "text" ),
END_DATADESC()

// the collar that keeps an alien slave under control: zaps it with two beams from the wall
constexpr int COLLAR_BEAMS = 2;

class CItemSlaveCollar : public CPointEntity
{
	DECLARE_CLASS( CItemSlaveCollar, CPointEntity );
public:
	void Precache( void ) override
	{
		PRECACHE_MODEL( "models/collar_test.mdl" );
		PRECACHE_MODEL( "sprites/lgtning.spr" );
		PRECACHE_SOUND( "weapons/electro4.wav" );
		PRECACHE_SOUND( "debris/zap4.wav" );
	}
	void Spawn( void ) override
	{
		Precache();
		SET_MODEL( edict(), "models/collar_test.mdl" );
		pev->solid = SOLID_NOT;
		if( FBitSet( pev->spawnflags, 1 ))
		{
			m_bOn = true;
			pev->nextthink = gpGlobals->time + 0.5f;
		}
	}
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override
	{
		if( !ShouldToggle( useType, m_bOn ))
			return;
		m_bOn = !m_bOn;
		pev->nextthink = gpGlobals->time + 0.01f;
	}
	void Think( void ) override
	{
		if( !m_bOn )
		{
			HideBeams();
			return;
		}

		UTIL_MakeAimVectors( GetAbsAngles( ));
		TraceResult tr;
		UTIL_TraceLine( GetAbsOrigin(), GetAbsOrigin() + gpGlobals->v_forward * 2048, ignore_monsters, edict(), &tr );
		const Vector from = tr.vecEndPos + Vector( 0, 0, 50 );
		for( int i = 0; i < COLLAR_BEAMS; i++ )
		{
			CBeam *pBeam = (CBeam *)(CBaseEntity *)m_hBeam[i];
			if( !pBeam )
			{
				pBeam = CBeam::BeamCreate( "sprites/lgtning.spr", 50 );
				if( !pBeam )
					continue;
				m_hBeam[i] = pBeam;
			}
			pBeam->PointEntInit( from, entindex( ));
			pBeam->SetEndAttachment( i + 1 );
			pBeam->SetColor( 180, 255, 96 );
			pBeam->SetBrightness( 255 );
			pBeam->SetNoise( 20 );
			ClearBits( pBeam->pev->effects, EF_NODRAW );
		}
		UTIL_Sparks( from );
		UTIL_EmitAmbientSound( edict(), tr.vecEndPos, "debris/zap4.wav", 0.5f, ATTN_NORM, 0, RANDOM_LONG( 140, 160 ));
		UTIL_EmitAmbientSound( edict(), tr.vecEndPos, "weapons/electro4.wav", 0.5f, ATTN_NORM, 0, RANDOM_LONG( 140, 160 ));
		pev->nextthink = gpGlobals->time + 5.0f;
	}
	void UpdateOnRemove( void ) override
	{
		for( EHANDLE &beam : m_hBeam )
		{
			if( beam != NULL )
				UTIL_Remove( beam );
		}
		BaseClass::UpdateOnRemove();
	}

	DECLARE_DATADESC();

private:
	void HideBeams( void )
	{
		for( EHANDLE &beam : m_hBeam )
		{
			if( beam != NULL )
				SetBits( beam->pev->effects, EF_NODRAW );
		}
	}

	EHANDLE	m_hBeam[COLLAR_BEAMS];
	bool	m_bOn = false;
};

LINK_ENTITY_TO_CLASS( item_slave_collar, CItemSlaveCollar );

BEGIN_DATADESC( CItemSlaveCollar )
	DEFINE_ARRAY( m_hBeam, FIELD_EHANDLE, COLLAR_BEAMS ),
	DEFINE_FIELD( m_bOn, FIELD_BOOLEAN ),
END_DATADESC()

// The emitter that opens, fires a beam at "lasertarget" and breaks down when it is hit too often
enum { EMITTER_CLOSED = 0, EMITTER_DEPLOY, EMITTER_OPEN, EMITTER_BROKEN1, EMITTER_BROKEN2, EMITTER_DEATH };
constexpr float EMITTER_STAGE = 150.0f;

class CFocusEmitter : public CBaseAnimating
{
	DECLARE_CLASS( CFocusEmitter, CBaseAnimating );
public:
	void Precache( void ) override
	{
		PRECACHE_MODEL( "models/focus_emitter.mdl" );
		PRECACHE_MODEL( "sprites/lgtning.spr" );
		PRECACHE_SOUND( "debris/beamstart4.wav" );
	}
	void KeyValue( KeyValueData *pkvd ) override
	{
		if( !ReadStringKey( pkvd, "deploy_target", m_iszDeployed ) && !ReadStringKey( pkvd, "death_target", m_iszDeath )
			&& !ReadStringKey( pkvd, "lasertarget", m_iszLaser ))
			BaseClass::KeyValue( pkvd );
	}
	void Spawn( void ) override
	{
		Precache();
		SET_MODEL( edict(), "models/focus_emitter.mdl" );
		pev->takedamage = DAMAGE_YES;
		pev->health = EMITTER_STAGE * 4;
		pev->solid = SOLID_BBOX;
		SetBits( pev->flags, FL_MONSTER );	// it is a thing to shoot at
		UTIL_SetSize( pev, Vector( -30, -30, 0 ), Vector( 30, 30, 700 ));
		SetBodygroup( 1, 2 );
		Play( EMITTER_CLOSED );
		if( FBitSet( pev->spawnflags, 1 ))
		{
			m_bOn = true;
			Play( EMITTER_OPEN );
		}
		pev->nextthink = gpGlobals->time + 0.5f;	// the target of the beam has to exist
	}
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override
	{
		if( m_bOn || pev->takedamage == DAMAGE_NO )
			return;
		m_bOn = true;
		Play( EMITTER_DEPLOY );
	}
	int TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType ) override
	{
		if( pevInflictor && pevInflictor->owner == edict( ))
			return 0;
		if( bitsDamageType & DMG_BLAST )
			flDamage *= 2.0f;
		return BaseClass::TakeDamage( pevInflictor, pevAttacker, flDamage, bitsDamageType );
	}
	void Killed( entvars_t *pevAttacker, int iGib ) override
	{
		pev->health = 0;
		pev->takedamage = DAMAGE_NO;
		ShowBeam( false );
		if( !FStringNull( m_iszDeath ))
			UTIL_FireTargets( m_iszDeath, this, this, USE_TOGGLE, 1.0f );
		Play( EMITTER_DEATH );
		m_flSmoke = gpGlobals->time + 3.0f;
		pev->nextthink = gpGlobals->time + 0.1f;
	}
	// info_emittertarget turns the gun towards itself
	void LookAt( const Vector &target )
	{
		Vector gun, angle;
		GetAttachment( 2, gun, angle );
		UTIL_MakeAimVectors( GetAbsAngles( ));
		const Vector dir = ( target - gun ).Normalize();
		Vector angles = UTIL_VecToAngles( Vector( DotProduct( gpGlobals->v_forward, dir ), -DotProduct( gpGlobals->v_right, dir ), DotProduct( gpGlobals->v_up, dir )));
		SetBoneController( 0, UTIL_AngleDiff( angles.y, 0.0f ));
		SetBoneController( 1, UTIL_AngleDiff( angles.x, 0.0f ));
	}
	void Think( void ) override
	{
		StudioFrameAdvance();
		pev->nextthink = gpGlobals->time + 0.1f;

		if( m_bOn && pev->takedamage != DAMAGE_NO && pev->sequence != EMITTER_DEPLOY && m_hBeam == NULL )
			ShowBeam( true );

		switch( pev->sequence )
		{
		case EMITTER_DEPLOY:
			if( m_fSequenceFinished )
			{
				Play( EMITTER_OPEN );
				if( !FStringNull( m_iszDeployed ))
					UTIL_FireTargets( m_iszDeployed, this, this, USE_ON, 1.0f );
				UTIL_EmitAmbientSound( edict(), GetAbsOrigin(), "debris/beamstart4.wav", 0.5f, ATTN_NORM, 0, RANDOM_LONG( 140, 160 ));
				UTIL_ScreenFadeAll( Vector( 255, 255, 255 ), 1.0f, 0.1f, 150, 0 );
			}
			break;
		case EMITTER_OPEN:
			if( pev->health < EMITTER_STAGE * 3 )
				Play( EMITTER_BROKEN1 );
			break;
		case EMITTER_BROKEN1:
			if( pev->health < EMITTER_STAGE * 2 )
				Play( EMITTER_BROKEN2 );
			break;
		case EMITTER_DEATH:
			if( gpGlobals->time < m_flSmoke )
				UTIL_Sparks( GetAbsOrigin() + Vector( RANDOM_FLOAT( -100, 100 ), RANDOM_FLOAT( -100, 100 ), RANDOM_FLOAT( 50, 200 )));
			else
				pev->nextthink = 0.0f;
			break;
		}
	}
	void UpdateOnRemove( void ) override
	{
		if( m_hBeam != NULL )
			UTIL_Remove( m_hBeam );
		BaseClass::UpdateOnRemove();
	}

	DECLARE_DATADESC();

private:
	void Play( int sequence )
	{
		pev->sequence = sequence;
		pev->frame = 0;
		ResetSequenceInfo();
	}
	void ShowBeam( bool show )
	{
		if( !show )
		{
			if( m_hBeam != NULL )
				UTIL_Remove( m_hBeam );
			return;
		}
		CBaseEntity *pTarget = FStringNull( m_iszLaser ) ? NULL : UTIL_FindEntityByTargetname( NULL, STRING( m_iszLaser ));
		CBeam *pBeam = pTarget ? CBeam::BeamCreate( "sprites/lgtning.spr", 50 ) : NULL;
		if( !pBeam )
			return;
		pBeam->PointEntInit( pTarget->GetAbsOrigin(), entindex( ));
		pBeam->SetEndAttachment( 2 );
		pBeam->SetColor( 255, 255, 255 );
		pBeam->SetScrollRate( 35 );
		pBeam->SetNoise( 3 );
		m_hBeam = pBeam;
	}

	EHANDLE	m_hBeam;
	string_t	m_iszDeployed = iStringNull;
	string_t	m_iszDeath = iStringNull;
	string_t	m_iszLaser = iStringNull;
	float	m_flSmoke = 0.0f;
	bool	m_bOn = false;
};

LINK_ENTITY_TO_CLASS( item_focusemitter, CFocusEmitter );

BEGIN_DATADESC( CFocusEmitter )
	DEFINE_FIELD( m_hBeam, FIELD_EHANDLE ),
	DEFINE_KEYFIELD( m_iszDeployed, FIELD_STRING, "deploy_target" ),
	DEFINE_KEYFIELD( m_iszDeath, FIELD_STRING, "death_target" ),
	DEFINE_KEYFIELD( m_iszLaser, FIELD_STRING, "lasertarget" ),
	DEFINE_FIELD( m_flSmoke, FIELD_TIME ),
	DEFINE_FIELD( m_bOn, FIELD_BOOLEAN ),
END_DATADESC()

// turns the emitter towards itself and fires its target
class CEmitterTarget : public CPointEntity
{
	DECLARE_CLASS( CEmitterTarget, CPointEntity );
public:
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override
	{
		CBaseEntity *pFound = UTIL_FindEntityByClassname( NULL, "item_focusemitter" );
		if( pFound )
			static_cast<CFocusEmitter *>( pFound )->LookAt( GetAbsOrigin( ));
		SUB_UseTargets( this, USE_TOGGLE, 0.0f );
	}
};

LINK_ENTITY_TO_CLASS( info_emittertarget, CEmitterTarget );

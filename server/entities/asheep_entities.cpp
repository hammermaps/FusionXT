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
// Small entities of Azure Sheep: triggers, the vest, litter and the effect of an arriving alien
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "items.h"
#include "entity_sounds.h"
#include "key_reader.h"
#include "warpball.h"
#include "studio.h"

// kills the monsters called "monstername"
class CTriggerDie : public CPointEntity
{
	DECLARE_CLASS( CTriggerDie, CPointEntity );
public:
	void KeyValue( KeyValueData *pkvd ) override
	{
		if( !ReadStringKey( pkvd, "monstername", m_iszMonster ))
			BaseClass::KeyValue( pkvd );
	}
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override
	{
		if( FStringNull( m_iszMonster ))
			return;
		CBaseEntity *pKiller = pActivator ? pActivator : pCaller ? pCaller : this;
		CBaseEntity *pTarget = NULL;
		while(( pTarget = UTIL_FindEntityByTargetname( pTarget, STRING( m_iszMonster ))) != NULL )
		{
			if( pTarget->MyMonsterPointer() && pTarget->IsAlive( ))
				pTarget->Killed( pKiller->pev, GIB_NEVER );
		}
	}

	DECLARE_DATADESC();

private:
	string_t	m_iszMonster;
};

LINK_ENTITY_TO_CLASS( trigger_die, CTriggerDie );

BEGIN_DATADESC( CTriggerDie )
	DEFINE_KEYFIELD( m_iszMonster, FIELD_STRING, "monstername" ),
END_DATADESC()

// gives the companion called "katename" its full health back, once
class CTriggerKateHealth : public CPointEntity
{
	DECLARE_CLASS( CTriggerKateHealth, CPointEntity );
public:
	void KeyValue( KeyValueData *pkvd ) override
	{
		if( !ReadStringKey( pkvd, "katename", m_iszKate ))
			BaseClass::KeyValue( pkvd );
	}
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override
	{
		CBaseEntity *pKate = FStringNull( m_iszKate ) ? NULL : UTIL_FindEntityByTargetname( NULL, STRING( m_iszKate ));
		if( pKate )
			pKate->TakeHealth( pKate->pev->max_health, DMG_GENERIC );
		else
			ALERT( at_error, "%s: there is no \"%s\"\n", GetClassname(), STRING( m_iszKate ));
		UTIL_Remove( this );
	}

	DECLARE_DATADESC();

private:
	string_t	m_iszKate;
};

LINK_ENTITY_TO_CLASS( trigger_katehealth, CTriggerKateHealth );

BEGIN_DATADESC( CTriggerKateHealth )
	DEFINE_KEYFIELD( m_iszKate, FIELD_STRING, "katename" ),
END_DATADESC()

// the vest of a guard: a little armor for who has neither the suit nor any armor
static const sound_script_default_t SOUND_VEST = { "Armor.Pickup", CHAN_AUTO, { "armor/pickup.wav" } };

class CItemVest : public CItem
{
	DECLARE_CLASS( CItemVest, CItem );
public:
	void Spawn( void ) override
	{
		Precache();
		SET_MODEL( edict(), pev->model ? STRING( pev->model ) : "models/w_suit.mdl" );
		BaseClass::Spawn();
	}
	void Precache( void ) override
	{
		PRECACHE_MODEL( pev->model ? STRING( pev->model ) : "models/w_suit.mdl" );
		PrecacheSoundScript( SOUND_VEST );
	}
	BOOL MyTouch( CBasePlayer *pPlayer ) override
	{
		if( pPlayer->pev->armorvalue > 0 || pPlayer->HasWeapon( WEAPON_SUIT ))
			return FALSE;
		pPlayer->pev->armorvalue = 15;
		PlayPickupSound( pPlayer, SOUND_VEST.name );
		return TRUE;
	}
};

LINK_ENTITY_TO_CLASS( item_armor, CItemVest );

// Something lying around: a piece of a body or litter. It falls to the floor and tumbles when hit.
class CLitter : public CBaseAnimating
{
	DECLARE_CLASS( CLitter, CBaseAnimating );
public:
	void Spawn( void ) override
	{
		const int choice = pev->body;
		int part = 0, skin = 0;
		const char *model;

		if( FClassnameIs( pev, "monster_bodypart" ))
		{
			// 0 any, 1 human, 2 soldier, more: that part of a human
			const bool soldier = choice == 2 || ( choice == 0 && !RANDOM_LONG( 0, 15 ));
			model = soldier ? "models/gib_hgrunt.mdl" : "models/hgibs.mdl";
			part = choice > 2 ? choice - 3 : -1;
		}
		else
		{
			// parts of garbagegibs.mdl: paper 0 1 2, glass 4, sandwich 5, apple 6, banana 7, magazine 8, brown paper 9, can 11
			static const int ANY[] = { 0, 1, 4, 6, 7, 8, 9, 11 }, PAPER[] = { 0, 1, 2 }, FOOD[] = { 4, 5, 6, 7, 11 }, MAGAZINE[] = { 8, 9 };
			static const int SINGLE[] = { 0, 1, 2, 4, 5, 6, 7 };	// 5 to 11
			const bool can = ( choice >= 12 && choice <= 17 ) || (( choice == 0 || choice == 2 || choice == 4 ) && RANDOM_LONG( 0, 1 ));
			model = can ? "models/can.mdl" : "models/garbagegibs.mdl";
			if( can )
				skin = choice >= 12 ? choice - 12 : RANDOM_LONG( 0, 5 );
			else if( choice == 1 )
				part = PAPER[RANDOM_LONG( 0, ARRAYSIZE( PAPER ) - 1 )];
			else if( choice == 2 )
				part = FOOD[RANDOM_LONG( 0, ARRAYSIZE( FOOD ) - 1 )];
			else if( choice == 3 )
				part = MAGAZINE[RANDOM_LONG( 0, ARRAYSIZE( MAGAZINE ) - 1 )];
			else if( choice >= 5 && choice <= 11 )
				part = SINGLE[choice - 5];
			else if( choice == 4 || choice == 18 )
				part = 11;
			else if( choice == 19 || choice == 20 )
				part = MAGAZINE[choice - 19];
			else
				part = ANY[RANDOM_LONG( 0, ARRAYSIZE( ANY ) - 1 )];
		}

		pev->model = MAKE_STRING( model );
		Precache();
		SET_MODEL( edict(), model );
		pev->body = 0;
		pev->skin = skin;
		const studiohdr_t *header = (const studiohdr_t *)GET_MODEL_PTR( edict( ));
		const int parts = header && header->numbodyparts > 0 ? ((const mstudiobodyparts_t *)((const byte *)header + header->bodypartindex))->nummodels : 1;
		if( part < 0 )
			part = RANDOM_LONG( 0, Q_max( parts - 1, 0 ));
		SetBodygroup( 0, Q_min( part, Q_max( parts - 1, 0 )));

		pev->solid = SOLID_NOT;
		pev->movetype = MOVETYPE_TOSS;
		UTIL_SetSize( pev, g_vecZero, g_vecZero );
		SetThink( &CLitter::Settle );
		pev->nextthink = gpGlobals->time + 0.5f;
	}
	void Precache( void ) override { PRECACHE_MODEL( STRING( pev->model )); }
	void Settle( void )
	{
		BecomePhysicsItem();
		SetThink( NULL );
	}

	DECLARE_DATADESC();
};

LINK_ENTITY_TO_CLASS( monster_bodypart, CLitter );
LINK_ENTITY_TO_CLASS( monster_garbage, CLitter );

BEGIN_DATADESC( CLitter )
	DEFINE_FUNCTION( Settle ),
END_DATADESC()

// The alien comes: the effect of a teleport in green or red, once.
class CSpawnerEffect : public CPointEntity
{
	DECLARE_CLASS( CSpawnerEffect, CPointEntity );
public:
	void Precache( void ) override { Warpballs_Precache( Effect( )); }
	void Spawn( void ) override
	{
		Precache();
		BaseClass::Spawn();
	}
	void KeyValue( KeyValueData *pkvd ) override
	{
		if( ReadKey( pkvd, "spawntype", m_iType ) || ReadKey( pkvd, "beamcount", m_iBeams ) || ReadKey( pkvd, "spritescale", m_flScale )
			|| ReadKey( pkvd, "spawnvol", m_flVolume ) || ReadKey( pkvd, "lightrad", m_iLight ))
			return;
		BaseClass::KeyValue( pkvd );
	}
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override
	{
		Warpballs_Play( Effect(), GetAbsOrigin(), this );
		SetUse( NULL );
		SetThink( &CBaseEntity::SUB_Remove );
		pev->nextthink = gpGlobals->time + 3.0f;	// the sounds come from the entity
	}

	DECLARE_DATADESC();

private:
	warpball_t Effect( void ) const
	{
		warpball_t effect;
		const bool red = m_iType != 0;
		for( visual_t &sprite : effect.sprites )
		{
			if( red )
				sprite.color[0] = 210, sprite.color[1] = 77, sprite.color[2] = 130;
			sprite.scale = m_flScale;
		}
		if( red )
			effect.beam.color[0] = 243, effect.beam.color[1] = 20, effect.beam.color[2] = 100;
		for( warpball_sound_t &sound : effect.sounds )
			sound.volume = m_flVolume;
		effect.beamRadius = 100;
		effect.beamCount = (float)m_iBeams;
		effect.light = visual_default_t( "" ).Color( red ? 210 : 77, red ? 77 : 210, 130 ).Radius( m_iLight * 10.0f ).Life( 2.0f ).visual;
		return effect;
	}

	int	m_iType = 0;
	int	m_iBeams = 16;
	int	m_iLight = 24;
	float	m_flScale = 1.0f;
	float	m_flVolume = 0.8f;
};

LINK_ENTITY_TO_CLASS( env_spawnereffect, CSpawnerEffect );

BEGIN_DATADESC( CSpawnerEffect )
	DEFINE_KEYFIELD( m_iType, FIELD_INTEGER, "spawntype" ),
	DEFINE_KEYFIELD( m_iBeams, FIELD_INTEGER, "beamcount" ),
	DEFINE_KEYFIELD( m_iLight, FIELD_INTEGER, "lightrad" ),
	DEFINE_KEYFIELD( m_flScale, FIELD_FLOAT, "spritescale" ),
	DEFINE_KEYFIELD( m_flVolume, FIELD_FLOAT, "spawnvol" ),
END_DATADESC()

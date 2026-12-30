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

player_commands.cpp - impulse and cheat commands, sprays and blood of the player, split from player.cpp

*/

#include "extdll.h"
#include "util.h"

#include "cbase.h"
#include "entity_templates.h"
#include "player_templates.h"
#include "filesystem_utils.h"
#include "env_weather.h"
#include "player.h"
#include "monster_info.h"
#include "game_features.h"
#include "skill_values.h"
#include "trains.h"
#include "func_vehicle.h"
#include "nodes.h"
#include "weapon_templates.h"
#include "weapons.h"
#include "soundent.h"
#include "monsters.h"
#include "shake.h"
#include "decals.h"
#include "gamerules.h"
#include "game.h"
#include "hltv.h"
#include "user_messages.h"
#include "ropes/CRope.h"
#include "mathlib.h"
#include "weapons/egon.h"
#include "weapons/gauss.h"
#include "cycler_weapon.h"
#include "fx_flags.h"
#include <algorithm>
#include "safe_string.h"
#include "entity_templates.h"
#include "ai_utility.h"
#include "follow_trail.h"
#include "player_local.h"



//==============================================
// !!!UNDONE:ultra temporary SprayCan entity to apply
// decal frame at a time. For PreAlpha CD
//==============================================
class CSprayCan : public CBaseEntity
{
	DECLARE_CLASS( CSprayCan, CBaseEntity );
public:
	void	Spawn( CBaseEntity *pOwner );
	void	Think( void );

	virtual int ObjectCaps( void ) { return FCAP_DONT_SAVE; }
};

void CSprayCan::Spawn( CBaseEntity *pOwner )
{
	SetAbsOrigin( pOwner->GetAbsOrigin() + Vector ( 0, 0, 32 ));
	SetAbsAngles( pOwner->pev->v_angle );
	pev->owner = pOwner->edict();
	pev->frame = 0;

	SetNextThink( 0.1 );
	EmitSoundScript( "SprayCan.Paint" );
}

void CSprayCan::Think( void )
{
	TraceResult	tr;	
	int playernum;
	int nFrames;
	CBasePlayer *pPlayer;
	
	pPlayer = (CBasePlayer *)GET_PRIVATE(pev->owner);

	if (pPlayer)
		nFrames = pPlayer->GetCustomDecalFrames();
	else
		nFrames = -1;

	playernum = ENTINDEX(pev->owner);
	
	// ALERT(at_console, "Spray by player %i, %i of %i\n", playernum, (int)(pev->frame + 1), nFrames);

	UTIL_MakeVectors( GetAbsAngles( ));
	UTIL_TraceLine( GetAbsOrigin(), GetAbsOrigin() + gpGlobals->v_forward * 128, dont_ignore_monsters, pev->owner, &tr );

	// No customization present.
	if (nFrames == -1)
	{
		CBaseEntity *pEntity = CBaseEntity::Instance( tr.pHit );

		if( pEntity && UTIL_GetModelType( pEntity->pev->modelindex ) == mod_studio )
			UTIL_StudioDecalTrace( &tr, "{lambda06" );
		else 
			UTIL_DecalTrace( &tr, "{lambda06" );

		UTIL_Remove( this );
	}
	else
	{
		UTIL_PlayerDecalTrace( &tr, playernum, pev->frame );
		// Just painted last custom frame.
		if( pev->frame++ >= (nFrames - 1))
			UTIL_Remove( this );
	}

	SetNextThink( 0.1 );
}

class CBloodSplat : public CBaseEntity
{
	DECLARE_CLASS( CBloodSplat, CBaseEntity );
public:
	void Spawn( CBaseEntity *pOwner );
	void Spray( void );
};

void CBloodSplat :: Spawn( CBaseEntity *pOwner )
{
	SetAbsOrigin( pOwner->GetAbsOrigin() + Vector ( 0, 0, 32 ));
	SetAbsAngles( pOwner->pev->v_angle );
	pev->owner = pOwner->edict();

	SetThink( &CBloodSplat::Spray );
	SetNextThink( 0.1 );
}

void CBloodSplat::Spray ( void )
{
	TraceResult tr;	
	
	if( g_Language != LANGUAGE_GERMAN )
	{
		UTIL_MakeVectors( GetAbsAngles() );
		UTIL_TraceLine( GetAbsOrigin(), GetAbsOrigin() + gpGlobals->v_forward * 256, dont_ignore_monsters, pev->owner, &tr );

		CBaseEntity *pEntity = CBaseEntity::Instance( tr.pHit );

		if( pEntity && UTIL_GetModelType( pEntity->pev->modelindex ) == mod_studio )
			UTIL_BloodStudioDecalTrace( &tr, BLOOD_COLOR_RED );
		else UTIL_BloodDecalTrace( &tr, BLOOD_COLOR_RED );
	}

	SetThink( &CBaseEntity::SUB_Remove );
	SetNextThink( 0.1 );
}

//==============================================

void CBasePlayer::GiveNamedItem( const char *pszName )
{
	CBaseEntity *pEnt = CreateEntityByName( pszName );

	if( !pEnt )
	{
		ALERT ( at_console, "NULL Ent in GiveNamedItem!\n" );
		return;
	}

	pEnt->SetAbsOrigin( GetAbsOrigin() );
	pEnt->pev->spawnflags |= SF_NORESPAWN;

	DispatchSpawn( pEnt->edict() );
	DispatchTouch( pEnt->edict(), ENT( pev ) );
}

CBaseEntity *FindEntityForward( CBaseEntity *pMe )
{
	TraceResult tr;

	UTIL_MakeVectors( pMe->pev->v_angle );
	UTIL_TraceLine( pMe->EyePosition(), pMe->EyePosition() + gpGlobals->v_forward * 8192, dont_ignore_monsters, pMe->edict(), &tr );

	if( tr.flFraction != 1.0 && !FNullEnt( tr.pHit ))
	{
		CBaseEntity *pHit = CBaseEntity::Instance( tr.pHit );
		return pHit;
	}
	return NULL;
}

void CBasePlayer::ImpulseCommands( )
{
	TraceResult	tr;// UNDONE: kill me! This is temporary for PreAlpha CDs

	// Handle use events
	PlayerUse();
		
	int iImpulse = (int)pev->impulse;

	// custom handled buttons
	if( iImpulse >= 1 && iImpulse <= 50 )
	{
		UTIL_FireTargets( "game_firetarget", this, this, USE_TOGGLE, iImpulse );
		pev->impulse = 0;
		return;
	}

	switch (iImpulse)
	{
	case 99:
		{

		int iOn;

		if (!gmsgLogo)
		{
			iOn = 1;
			gmsgLogo = REG_USER_MSG("Logo", 1);
		} 
		else 
		{
			iOn = 0;
		}
		
		ASSERT( gmsgLogo > 0 );
		// send "health" update message
		MESSAGE_BEGIN( MSG_ONE, gmsgLogo, NULL, pev );
			WRITE_BYTE(iOn);
		MESSAGE_END();

		if(!iOn)
			gmsgLogo = 0;
		break;
		}
	case 100:
		// temporary flashlight for level designers
		if( FlashlightIsOn() )
		{
			FlashlightTurnOff();
		}
		else 
		{
			FlashlightTurnOn();
		}
		break;
	case 201:// paint decal
		if ( gpGlobals->time < m_flNextDecalTime )
		{
			// too early!
			break;
		}

		UTIL_MakeVectors( pev->v_angle );
		UTIL_TraceLine( EyePosition(), EyePosition() + gpGlobals->v_forward * 128, dont_ignore_monsters, edict(), &tr );

		if ( tr.flFraction != 1.0 )
		{
			// line hit something, so paint a decal
			m_flNextDecalTime = gpGlobals->time + decalfrequency.value;
			CSprayCan *pCan = GetClassPtr((CSprayCan *)NULL);
			pCan->Spawn( this );
		}

		break;

	default:
		// check all of the cheat impulse commands now
		CheatImpulseCommands( iImpulse );
		break;
	}
	
	pev->impulse = 0;
}

const char *pHitboxNames[] =
{
"Generic",
"Head",
"Chest",
"Stomach",
"Left Arm",
"Right Arm",
"Left Leg",
"Right Leg",
"Unknown8",
"Unknown9",
"Unknown10",
"Unknown11",
"Unknown12",
"Unknown13",
"Unknown14",
"Unknown15",
"",
};

//=========================================================
//=========================================================
void CBasePlayer::CheatImpulseCommands( int iImpulse )
{
	if( g_flWeaponCheat == 0.0 )
	{
		return;
	}

	CBaseEntity *pEntity;
	TraceResult tr;

	switch( iImpulse )
	{
	case 76:
		UTIL_MakeVectors( Vector( 0, pev->v_angle.y, 0 ));
		Create( "monster_human_grunt", GetAbsOrigin() + gpGlobals->v_forward * 128, GetAbsAngles( ));
		break;
	case 101:
		gEvilImpulse101 = TRUE;
		GiveNamedItem( "item_suit" );
		GiveNamedItem( "item_battery" );
		GiveNamedItem( "weapon_crowbar" );
		GiveNamedItem( "weapon_9mmhandgun" );
		GiveNamedItem( "ammo_9mmclip" );
		GiveNamedItem( "weapon_shotgun" );
		GiveNamedItem( "ammo_buckshot" );
		GiveNamedItem( "weapon_9mmAR" );
		GiveNamedItem( "ammo_9mmAR" );
		GiveNamedItem( "ammo_ARgrenades" );
		GiveNamedItem( "weapon_handgrenade" );
		GiveNamedItem( "weapon_tripmine" );
		GiveNamedItem( "weapon_357" );
		GiveNamedItem( "ammo_357" );
		GiveNamedItem( "weapon_crossbow" );
		GiveNamedItem( "ammo_crossbow" );
		GiveNamedItem( "weapon_egon" );
		GiveNamedItem( "weapon_gauss" );
		GiveNamedItem( "ammo_gaussclip" );
		GiveNamedItem( "weapon_rpg" );
		GiveNamedItem( "ammo_rpgclip" );
		GiveNamedItem( "weapon_satchel" );
		GiveNamedItem( "weapon_snark" );
		GiveNamedItem( "weapon_hornetgun" );
		for( const optional_weapon_t &weapon : g_optionalWeapons )
		{
			if( !weapon.IsAvailable( ))
				continue;
			GiveNamedItem( weapon.name );
			if( weapon.ammo )
				GiveNamedItem( weapon.ammo );
		}
		for( const auto &[name, entry] : WeaponTemplates_All().Templates( ))
		{
			const weapon_place_t *place = WeaponTemplates_Place( name.c_str( ));
			if( place && place->generic && IsGenericWeaponUsed( entry ))
				GiveNamedItem( place->name );
		}
		gEvilImpulse101 = FALSE;
		break;
	case 102:
		// Gibbage!!!
		CGib::SpawnRandomGibs( pev, 1, 1 );
		break;

	case 103:
		// What the hell are you doing?
		pEntity = FindEntityForward( this );
		if ( pEntity )
		{
			CBaseMonster *pMonster = pEntity->MyMonsterPointer();
			if ( pMonster )
				pMonster->ReportAIState();
		}
		break;

	case 104:
		// Dump all of the global state varaibles (and global entity names)
		gGlobalState.DumpGlobals();
		break;

	case	105:// player makes no sound for monsters to hear.
		{
			if ( m_fNoPlayerSound )
			{
				ALERT ( at_console, "Player is audible\n" );
				m_fNoPlayerSound = FALSE;
			}
			else
			{
				ALERT ( at_console, "Player is silent\n" );
				m_fNoPlayerSound = TRUE;
			}
			break;
		}

	case 106:
		// Give me the classname and targetname of this entity.
		pEntity = FindEntityForward( this );
		if ( pEntity )
			pEntity->ReportInfo();
		break;

	case 107:
		{
			TraceResult tr;

			edict_t *pWorld = INDEXENT( 0 );

			Vector start = EyePosition();
			Vector end = start + gpGlobals->v_forward * 1024;
			UTIL_TraceLine( start, end, dont_ignore_monsters, edict(), &tr );
			if ( tr.pHit )
				pWorld = tr.pHit;

			if( pWorld->v.solid == SOLID_BSP )
			{
				const char *pTextureName = TRACE_TEXTURE( pWorld, start, end );
				if ( pTextureName )
					ALERT( at_console, "Texture: %s\n", pTextureName );
			}
			else ALERT( at_console, "Hitgroup: %s\n", pHitboxNames[tr.iHitgroup] );
		}
		break;
	case	195:// show shortest paths for entire level to nearest node
		{
			Create( "node_viewer_fly", GetAbsOrigin(), GetAbsAngles( ));
		}
		break;
	case	196:// show shortest paths for entire level to nearest node
		{
			Create( "node_viewer_large", GetAbsOrigin(), GetAbsAngles( ));
		}
		break;
	case	197:// show shortest paths for entire level to nearest node
		{
			Create( "node_viewer_human", GetAbsOrigin(), GetAbsAngles( ));
		}
		break;
	case	199:// show nearest node and all connections
		{
			ALERT( at_console, "%d\n", WorldGraph.FindNearestNode( GetAbsOrigin(), bits_NODE_GROUP_REALM ));
			WorldGraph.ShowNodeConnections( WorldGraph.FindNearestNode ( GetAbsOrigin(), bits_NODE_GROUP_REALM ));
		}
		break;
	case	202:// Random blood splatter
		UTIL_MakeVectors(pev->v_angle);
		UTIL_TraceLine ( EyePosition(), EyePosition() + gpGlobals->v_forward * 128, dont_ignore_monsters, edict(), &tr );

		if ( tr.flFraction != 1.0 )
		{// line hit something, so paint a decal
			CBloodSplat *pBlood = GetClassPtr((CBloodSplat *)NULL);
			pBlood->Spawn( this );
		}
		break;
	case	203:// remove creature.
		pEntity = FindEntityForward( this );
		if ( pEntity )
		{
			if( pEntity != g_pWorld )
				UTIL_Remove( pEntity );
		}
		break;
	}
}

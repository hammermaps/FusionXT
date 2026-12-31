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

===== player.cpp ========================================================

  functions dealing with the player

*/

#include "extdll.h"
#include "util.h"

#include "cbase.h"
#include "entity_templates.h"
#include "player_templates.h"
#include "filesystem_utils.h"
#include "env_weather.h"
#include "player.h"
#include "weather_exposure.h"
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
#include "coop.h"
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

// #define DUCKFIX

extern DLL_GLOBAL ULONG		g_ulModelIndexPlayer;
extern DLL_GLOBAL BOOL		g_fGameOver;
extern DLL_GLOBAL	BOOL	g_fDrawLines;
int gEvilImpulse101;
extern DLL_GLOBAL int		g_iSkillLevel, gDisplayTitle;


BOOL gInitHUD = TRUE;

extern void CopyToBodyQue( CBaseEntity *pCorpse );
extern void respawn( CBaseEntity *pClient, BOOL fCopyCorpse );
extern Vector VecBModelOrigin(entvars_t *pevBModel );
extern edict_t *EntSelectSpawnPoint( CBaseEntity *pPlayer );

// the world node graph
extern CGraph	WorldGraph;

// Global Savedata for player
BEGIN_DATADESC( CBasePlayer )
	DEFINE_ARRAY( m_vecTrail, FIELD_POSITION_VECTOR, AI_TRAIL_SIZE ),
	DEFINE_ARRAY( m_iTrailFlags, FIELD_INTEGER, AI_TRAIL_SIZE ),
	DEFINE_FIELD( m_iTrailCount, FIELD_INTEGER ),
	DEFINE_FIELD( m_iTrailFirst, FIELD_INTEGER ),
	DEFINE_FIELD( m_vecTrailGround, FIELD_POSITION_VECTOR ),
	DEFINE_FIELD( m_iszStepSet, FIELD_STRING ),
	DEFINE_FIELD( m_flFlashLightTime, FIELD_TIME ),
	DEFINE_FIELD( m_iFlashBattery, FIELD_INTEGER ),

	DEFINE_FIELD( m_afButtonLast, FIELD_INTEGER ),
	DEFINE_FIELD( m_afButtonPressed, FIELD_INTEGER ),
	DEFINE_FIELD( m_afButtonReleased, FIELD_INTEGER ),

	DEFINE_AUTO_ARRAY( m_rgItems, FIELD_INTEGER ),
	DEFINE_FIELD( m_afPhysicsFlags, FIELD_INTEGER ),

	DEFINE_FIELD( m_flTimeStepSound, FIELD_TIME ),
	DEFINE_FIELD( m_flTimeWeaponIdle, FIELD_TIME ),
	DEFINE_FIELD( m_flSwimTime, FIELD_TIME ),
	DEFINE_FIELD( m_flDuckTime, FIELD_TIME ),
	DEFINE_FIELD( m_flWallJumpTime, FIELD_TIME ),

	DEFINE_FIELD( m_flSuitUpdate, FIELD_TIME ),
	DEFINE_AUTO_ARRAY( m_rgSuitPlayList, FIELD_INTEGER ),
	DEFINE_FIELD( m_iSuitPlayNext, FIELD_INTEGER ),
	DEFINE_AUTO_ARRAY( m_rgiSuitNoRepeat, FIELD_INTEGER ),
	DEFINE_AUTO_ARRAY( m_rgflSuitNoRepeatTime, FIELD_TIME ),
	DEFINE_FIELD( m_lastDamageAmount, FIELD_INTEGER ),

	DEFINE_AUTO_ARRAY( m_rgpPlayerItems, FIELD_CLASSPTR ),
	DEFINE_FIELD( m_pActiveItem, FIELD_CLASSPTR ),
	DEFINE_FIELD( m_pLastItem, FIELD_CLASSPTR ),
	
	DEFINE_AUTO_ARRAY( m_rgAmmo, FIELD_INTEGER ),
	DEFINE_AUTO_ARRAY( m_iMaxAmmo, FIELD_INTEGER ),
	DEFINE_AUTO_ARRAY( m_iszJournalSections, FIELD_STRING ),
	DEFINE_AUTO_ARRAY( m_iszJournalRecords, FIELD_STRING ),
	DEFINE_AUTO_ARRAY( m_iszObjectiveIds, FIELD_STRING ),
	DEFINE_AUTO_ARRAY( m_iszObjectiveTexts, FIELD_STRING ),
	DEFINE_AUTO_ARRAY( m_iszObjectiveMarkers, FIELD_STRING ),
	DEFINE_AUTO_ARRAY( m_hMessageBoxes, FIELD_EHANDLE ),
	DEFINE_AUTO_ARRAY( m_vecMessageBoxOrigins, FIELD_POSITION_VECTOR ),
	DEFINE_AUTO_ARRAY( m_flMessageBoxDistances, FIELD_FLOAT ),
	DEFINE_FIELD( m_idrowndmg, FIELD_INTEGER ),
	DEFINE_FIELD( m_idrownrestored, FIELD_INTEGER ),
	DEFINE_FIELD( m_tSneaking, FIELD_TIME ),

	DEFINE_FIELD( m_iTrain, FIELD_INTEGER ),
	DEFINE_FIELD( m_bitsHUDDamage, FIELD_INTEGER ),
	DEFINE_FIELD( m_flFallVelocity, FIELD_FLOAT ),
	DEFINE_FIELD( m_fSafeFall, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_hCamera, FIELD_EHANDLE ),
	DEFINE_FIELD( m_bCameraProtects, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bCameraEndsByUse, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_iTargetVolume, FIELD_INTEGER ),
	DEFINE_AUTO_ARRAY( m_iszInventoryItems, FIELD_STRING ),
	DEFINE_AUTO_ARRAY( m_iInventoryCounts, FIELD_INTEGER ),
	DEFINE_FIELD( m_iRadcans, FIELD_INTEGER ),
	DEFINE_FIELD( m_iAdrenalines, FIELD_INTEGER ),
	DEFINE_FIELD( m_flAntidoteEnd, FIELD_TIME ),
	DEFINE_FIELD( m_flRadcanEnd, FIELD_TIME ),
	DEFINE_FIELD( m_flAdrenalineEnd, FIELD_TIME ),
	DEFINE_FIELD( m_iAdrenalineSaves, FIELD_INTEGER ),
	DEFINE_FIELD( m_iSuppressed, FIELD_INTEGER ),
	DEFINE_FIELD( m_iSuppressedByWeapon, FIELD_INTEGER ),
	DEFINE_FIELD( m_flStamina, FIELD_FLOAT ),
	DEFINE_FIELD( m_flStaminaRest, FIELD_TIME ),
	DEFINE_FIELD( m_flUsualSpeed, FIELD_FLOAT ),
	DEFINE_FIELD( m_bTired, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_flSpeedOverride, FIELD_FLOAT ),
	DEFINE_FIELD( m_iszPlayerTemplate, FIELD_STRING ),
	DEFINE_FIELD( m_bSpeedAbsolute, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_flMaxArmor, FIELD_FLOAT ),
	DEFINE_FIELD( m_flArmorStrength, FIELD_FLOAT ),
	DEFINE_FIELD( m_bOwnFlashlight, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bSuitLightRemoved, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bNightVision, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bMapConfigApplied, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bFlashlightOn, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bNightVisionOn, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bFlashlightFlicker, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_flNextFlicker, FIELD_TIME ),
	DEFINE_FIELD( m_iWeaponVolume, FIELD_INTEGER ),
	DEFINE_FIELD( m_iExtraSoundTypes, FIELD_INTEGER ),
	DEFINE_FIELD( m_iWeaponFlash, FIELD_INTEGER ),
	DEFINE_FIELD( m_fLongJump, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_iInCarState, FIELD_INTEGER ),
	DEFINE_FIELD( m_fInitHUD, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_tbdPrev, FIELD_TIME ),

	DEFINE_FIELD( m_pTank, FIELD_EHANDLE ),
	DEFINE_FIELD( m_pMonitor, FIELD_EHANDLE ),
	DEFINE_FIELD( m_pHoldableItem, FIELD_EHANDLE ),
	DEFINE_FIELD( m_pVehicle, FIELD_EHANDLE ),
	DEFINE_FIELD( m_hDrivenVehicle, FIELD_EHANDLE ),
	DEFINE_FIELD( m_iHideHUD, FIELD_INTEGER ),
	DEFINE_FIELD( m_iFOV, FIELD_INTEGER ),

	DEFINE_FIELD( m_iRainDripsPerSecond, FIELD_INTEGER ),
	DEFINE_FIELD( m_flRainWindX, FIELD_FLOAT ),
	DEFINE_FIELD( m_flRainWindY, FIELD_FLOAT ),
	DEFINE_FIELD( m_flRainRandX, FIELD_FLOAT ),
	DEFINE_FIELD( m_flRainRandY, FIELD_FLOAT ),

	DEFINE_FIELD( m_iRainIdealDripsPerSecond, FIELD_INTEGER ),
	DEFINE_FIELD( m_flRainIdealWindX, FIELD_FLOAT ),
	DEFINE_FIELD( m_flRainIdealWindY, FIELD_FLOAT ),
	DEFINE_FIELD( m_flRainIdealRandX, FIELD_FLOAT ),
	DEFINE_FIELD( m_flRainIdealRandY, FIELD_FLOAT ),

	DEFINE_FIELD( m_flRainEndFade, FIELD_TIME ),
	DEFINE_FIELD( m_flRainNextFadeUpdate, FIELD_TIME ),
	DEFINE_FIELD( m_flColdExposure, FIELD_FLOAT ),
	DEFINE_FIELD( m_flSandExposure, FIELD_FLOAT ),
	DEFINE_FIELD( m_flNextExposureCheck, FIELD_TIME ),

	DEFINE_AUTO_ARRAY( m_hKeyCatchers, FIELD_EHANDLE ),
	DEFINE_FIELD( m_iNumKeyCatchers, FIELD_INTEGER ),
 
	// holdable item stuff
	DEFINE_FIELD( m_vecHoldableItemPosition, FIELD_VECTOR ),
	DEFINE_FIELD( m_flHoldableItemDistance, FIELD_FLOAT ),
	
	DEFINE_FIELD( m_nCustomSprayFrames, FIELD_INTEGER ),
	DEFINE_FIELD( m_hRope, FIELD_EHANDLE ),
	DEFINE_AUTO_ARRAY( m_szAnimExtention, FIELD_CHARACTER ),
	DEFINE_FUNCTION( PlayerDeathThink ),
	DEFINE_FIELD( m_iSndRoomtype, FIELD_INTEGER ),
	DEFINE_FIELD( m_fInXen, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_vecDisplacerReturn, FIELD_POSITION_VECTOR ),
	DEFINE_FIELD( m_iDisplacerRoomtype, FIELD_INTEGER ),
END_DATADESC()	

LINK_ENTITY_TO_CLASS( player, CBasePlayer );



void CBasePlayer :: Pain( void )
{
	EmitSoundScript( "Player.Pain" );
}

/* 
 *
 */
Vector VecVelocityForDamage(float flDamage)
{
	Vector vec(RANDOM_FLOAT(-100,100), RANDOM_FLOAT(-100,100), RANDOM_FLOAT(200,300));

	if (flDamage > -50)
		vec = vec * 0.7;
	else if (flDamage > -200)
		vec = vec * 2;
	else
		vec = vec * 10;
	
	return vec;
}

//-----------------------------------------------------------------------------
// Sets the view angles
//-----------------------------------------------------------------------------
void CBasePlayer :: SnapEyeAngles( const Vector &viewAngles )
{
	pev->v_angle = viewAngles;
	pev->fixangle = TRUE;
}

int TrainSpeed(int iSpeed, int iMax)
{
	float fSpeed, fMax;
	int iBack, iRet = 0;

	fMax = (float)iMax;
	fSpeed = iSpeed;

	fSpeed = fSpeed/fMax;
	iBack = (fSpeed < 0.0f) ? 1 : 0;
	fSpeed = fabs( fSpeed );

	if (iSpeed == 0)
		iRet = TRAIN_NEUTRAL;
	else if (fSpeed < 0.33)
		iRet = (iBack) ? TRAIN_BACK_SLOW : TRAIN_SLOW;
	else if (fSpeed < 0.66)
		iRet = (iBack) ? TRAIN_BACK_MEDIUM : TRAIN_MEDIUM;
	else
		iRet = (iBack) ? TRAIN_BACK_FAST : TRAIN_FAST;

	return iRet;
}

void CBasePlayer :: DeathSound( void )
{
	// temporarily using pain sounds for death sounds
	if( RANDOM_LONG( 1, 5 ) <= 3 )
		EmitSoundScript( "Player.Death" );

	// play one of the suit death alarms
	//LRC- if no suit, then no flatline sound. (unless it's a deathmatch.)
	const player_template_t *playerTemplate = PlayerTemplate( this );
	const player_template_t::HevDead hevDead = playerTemplate ? playerTemplate->hevDead : player_template_t::HEV_DEAD_USUAL;
	if( hevDead == player_template_t::HEV_DEAD_NEVER || ( hevDead == player_template_t::HEV_DEAD_SUIT && !HasWeapon( WEAPON_SUIT )))
		return;
	if ( hevDead != player_template_t::HEV_DEAD_ALWAYS && !HasWeapon( WEAPON_SUIT ) && !g_pGameRules->IsDeathmatch() )
		return;

	// play one of the suit death alarms
	EMIT_GROUPNAME_SUIT(ENT(pev), "HEV_DEAD");
}

// override takehealth
// bitsDamageType indicates type of damage healed. 

int CBasePlayer :: TakeHealth( float flHealth, int bitsDamageType )
{
	return CBaseMonster :: TakeHealth (flHealth, bitsDamageType);

}

Vector CBasePlayer :: GetGunPosition( )
{
	return EyePosition();
}

//=========================================================
// TraceAttack
//=========================================================
void CBasePlayer :: TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType)
{
	if ( pev->takedamage )
	{
		m_LastHitGroup = ptr->iHitgroup;

		switch ( ptr->iHitgroup )
		{
		case HITGROUP_GENERIC:
			break;
		case HITGROUP_HEAD:
			flDamage *= gSkillData.plrHead;
			break;
		case HITGROUP_CHEST:
			flDamage *= gSkillData.plrChest;
			break;
		case HITGROUP_STOMACH:
			flDamage *= gSkillData.plrStomach;
			break;
		case HITGROUP_LEFTARM:
		case HITGROUP_RIGHTARM:
			flDamage *= gSkillData.plrArm;
			break;
		case HITGROUP_LEFTLEG:
		case HITGROUP_RIGHTLEG:
			flDamage *= gSkillData.plrLeg;
			break;
		default:
			break;
		}

		SpawnBlood(ptr->vecEndPos, BloodColor(), flDamage);// a little surface blood.
		TraceBleed( flDamage, vecDir, ptr, bitsDamageType );
		AddMultiDamage( pevAttacker, this, flDamage, bitsDamageType );
	}
}

/*
	Take some damage.  
	NOTE: each call to TakeDamage with bitsDamageType set to a time-based damage
	type will cause the damage time countdown to be reset.  Thus the ongoing effects of poison, radiation
	etc are implemented with subsequent calls to TakeDamage using DMG_GENERIC.
*/

#define ARMOR_RATIO	 0.2	// Armor Takes 80% of the damage

float CBasePlayer::GetDamageForHealth( float health, int bitsDamageType ) const
{
	if( health <= 0.0f || pev->armorvalue <= 0.0f || FBitSet( bitsDamageType, DMG_FALL|DMG_DROWN ))
		return Q_max( health, 0.0f );

	float strength = ArmorStrength();
	if( FBitSet( bitsDamageType, DMG_BLAST ) && g_pGameRules->IsMultiplayer( ))
		strength = Q_min( strength, 1.0f );
	return Q_min( health / ARMOR_RATIO, health + pev->armorvalue * strength );
}

void CBasePlayer::LetGoRope( void )
{
	if( !IsOnRope( ))
		return;

	if( CRope *rope = GetRope( ))
		rope->DetachObject();
	SetOnRopeState( false );
	SetRope( NULL );
	SetIsClimbing( false );
	pev->movetype = MOVETYPE_WALK;
	pev->solid = SOLID_SLIDEBOX;
}

int CBasePlayer :: TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType )
{
	// have suit diagnose the problem - ie: report damage type
	int bitsDamage = bitsDamageType;
	int ffound = TRUE;
	int fmajor;
	int fcritical;
	int fTookDamage;
	int ftrivial;
	float flRatio;
	float flBonus;
	float flHealthPrev = pev->health;

	if( m_bCameraProtects && m_hCamera != NULL )
		return 0;

	EntityTemplates_ProjectileDamage( pevInflictor, pevAttacker, flDamage );

	flBonus = 1.0f / ArmorStrength();	// points of armor that a point of health costs
	flRatio = ARMOR_RATIO;

	if ( ( bitsDamageType & DMG_BLAST ) && g_pGameRules->IsMultiplayer() )
	{
		// blasts damage armor more.
		flBonus = Q_max( flBonus, 1.0f );
	}

	// Already dead
	if ( !IsAlive() )
		return 0;
	// go take the damage first

	
	CBaseEntity *pAttacker = CBaseEntity::Instance(pevAttacker);

	if ( !g_pGameRules->FPlayerCanTakeDamage( this, pAttacker ) )
	{
		// Refuse the damage
		return 0;
	}

	// keep track of amount of damage last sustained
	m_lastDamageAmount = flDamage;

	// Armor. 
	if (pev->armorvalue && !(bitsDamageType & (DMG_FALL | DMG_DROWN)) )// armor doesn't protect against fall or drown damage!
	{
		float flNew = flDamage * flRatio;

		float flArmor;

		flArmor = (flDamage - flNew) * flBonus;

		// Does this use more armor than we have?
		if (flArmor > pev->armorvalue)
		{
			flArmor = pev->armorvalue;
			flArmor *= (1/flBonus);
			flNew = flDamage - flArmor;
			pev->armorvalue = 0;
		}
		else
			pev->armorvalue -= flArmor;
		
		flDamage = flNew;
	}

	// this cast to INT is critical!!! If a player ends up with 0.5 health, the engine will get that
	// as an int (zero) and think the player is dead! (this will incite a clientside screentilt, etc)
	m_bitsLastDamage = bitsDamageType;
	if( m_iAdrenalineSaves > 0 && m_flAdrenalineEnd > gpGlobals->time && !FBitSet( bitsDamageType, DMG_FALL|DMG_DROWN )
		&& (int)flDamage >= pev->health && flDamage < pev->max_health )
	{
		flDamage = pev->health - 1.0f;
		m_iAdrenalineSaves--;
	}
	fTookDamage = CBaseMonster::TakeDamage(pevInflictor, pevAttacker, (int)flDamage, bitsDamageType);

	// reset damage time countdown for each type of time based damage player just sustained

	{
		for (int i = 0; i < CDMG_TIMEBASED; i++)
			if (bitsDamageType & (DMG_PARALYZE << i))
				m_rgbTimeBasedDamage[i] = 0;
	}

	// tell director about it
	MESSAGE_BEGIN( MSG_SPEC, SVC_DIRECTOR );
		WRITE_BYTE ( 9 );	// command length in bytes
		WRITE_BYTE ( DRC_CMD_EVENT );	// take damage event
		WRITE_SHORT( ENTINDEX(this->edict()) );	// index number of primary entity
		WRITE_SHORT( ENTINDEX(ENT(pevInflictor)) );	// index number of secondary entity
		WRITE_LONG( 5 );   // eventflags (priority and flags)
	MESSAGE_END();


	// how bad is it, doc?

	ftrivial = (pev->health > 75 || m_lastDamageAmount < 5);
	fmajor = (m_lastDamageAmount > 25);
	fcritical = (pev->health < 30);

	// handle all bits set in this damage message,
	// let the suit give player the diagnosis

	// UNDONE: add sounds for types of damage sustained (ie: burn, shock, slash )

	// UNDONE: still need to record damage and heal messages for the following types

		// DMG_BURN	
		// DMG_FREEZE
		// DMG_BLAST
		// DMG_SHOCK

	m_bitsDamageType |= bitsDamage; // Save this so we can report it to the client
	m_bitsHUDDamage = -1;  // make sure the damage bits get resent

	while (fTookDamage && (!ftrivial || (bitsDamage & DMG_TIMEBASED)) && ffound && bitsDamage)
	{
		ffound = FALSE;

		if (bitsDamage & DMG_CLUB)
		{
			if (fmajor)
				SetSuitUpdate("!HEV_DMG4", FALSE, SUIT_NEXT_IN_30SEC);	// minor fracture
			bitsDamage &= ~DMG_CLUB;
			ffound = TRUE;
		}
		if (bitsDamage & (DMG_FALL | DMG_CRUSH))
		{
			if (fmajor)
				SetSuitUpdate("!HEV_DMG5", FALSE, SUIT_NEXT_IN_30SEC);	// major fracture
			else
				SetSuitUpdate("!HEV_DMG4", FALSE, SUIT_NEXT_IN_30SEC);	// minor fracture
	
			bitsDamage &= ~(DMG_FALL | DMG_CRUSH);
			ffound = TRUE;
		}
		
		if (bitsDamage & DMG_BULLET)
		{
			if (m_lastDamageAmount > 5)
				SetSuitUpdate("!HEV_DMG6", FALSE, SUIT_NEXT_IN_30SEC);	// blood loss detected
			//else
			//	SetSuitUpdate("!HEV_DMG0", FALSE, SUIT_NEXT_IN_30SEC);	// minor laceration
			
			bitsDamage &= ~DMG_BULLET;
			ffound = TRUE;
		}

		if (bitsDamage & DMG_SLASH)
		{
			if (fmajor)
				SetSuitUpdate("!HEV_DMG1", FALSE, SUIT_NEXT_IN_30SEC);	// major laceration
			else
				SetSuitUpdate("!HEV_DMG0", FALSE, SUIT_NEXT_IN_30SEC);	// minor laceration

			bitsDamage &= ~DMG_SLASH;
			ffound = TRUE;
		}
		
		if (bitsDamage & DMG_SONIC)
		{
			if (fmajor)
				SetSuitUpdate("!HEV_DMG2", FALSE, SUIT_NEXT_IN_1MIN);	// internal bleeding
			bitsDamage &= ~DMG_SONIC;
			ffound = TRUE;
		}

		if (bitsDamage & (DMG_POISON | DMG_PARALYZE))
		{
			SetSuitUpdate("!HEV_DMG3", FALSE, SUIT_NEXT_IN_1MIN);	// blood toxins detected
			bitsDamage &= ~(DMG_POISON | DMG_PARALYZE);
			ffound = TRUE;
		}

		if (bitsDamage & DMG_ACID)
		{
			SetSuitUpdate("!HEV_DET1", FALSE, SUIT_NEXT_IN_1MIN);	// hazardous chemicals detected
			bitsDamage &= ~DMG_ACID;
			ffound = TRUE;
		}

		if (bitsDamage & DMG_NERVEGAS)
		{
			SetSuitUpdate("!HEV_DET0", FALSE, SUIT_NEXT_IN_1MIN);	// biohazard detected
			bitsDamage &= ~DMG_NERVEGAS;
			ffound = TRUE;
		}

		if (bitsDamage & DMG_RADIATION)
		{
			SetSuitUpdate("!HEV_DET2", FALSE, SUIT_NEXT_IN_1MIN);	// radiation detected
			bitsDamage &= ~DMG_RADIATION;
			ffound = TRUE;
		}
		if (bitsDamage & DMG_SHOCK)
		{
			bitsDamage &= ~DMG_SHOCK;
			ffound = TRUE;
		}
	}

	pev->punchangle.x = -2;

	if (fTookDamage && !ftrivial && fmajor && flHealthPrev >= 75) 
	{
		// first time we take major damage...
		// turn automedic on if not on
		SetSuitUpdate("!HEV_MED1", FALSE, SUIT_NEXT_IN_30MIN);	// automedic on

		// give morphine shot if not given recently
		SetSuitUpdate("!HEV_HEAL7", FALSE, SUIT_NEXT_IN_30MIN);	// morphine shot
	}
	
	if (fTookDamage && !ftrivial && fcritical && flHealthPrev < 75)
	{

		// already took major damage, now it's critical...
		if (pev->health < 6)
			SetSuitUpdate("!HEV_HLTH3", FALSE, SUIT_NEXT_IN_10MIN);	// near death
		else if (pev->health < 20)
			SetSuitUpdate("!HEV_HLTH2", FALSE, SUIT_NEXT_IN_10MIN);	// health critical
	
		// give critical health warnings
		if (!RANDOM_LONG(0,3) && flHealthPrev < 50)
			SetSuitUpdate("!HEV_DMG7", FALSE, SUIT_NEXT_IN_5MIN); //seek medical attention
	}

	// if we're taking time based damage, warn about its continuing effects
	if (fTookDamage && (bitsDamageType & DMG_TIMEBASED) && flHealthPrev < 75)
		{
			if (flHealthPrev < 50)
			{
				if (!RANDOM_LONG(0,3))
					SetSuitUpdate("!HEV_DMG7", FALSE, SUIT_NEXT_IN_5MIN); //seek medical attention
			}
			else
				SetSuitUpdate("!HEV_HLTH1", FALSE, SUIT_NEXT_IN_10MIN);	// health dropping
		}

	return fTookDamage;
}

/*
 * GLOBALS ASSUMED SET:  g_ulModelIndexPlayer
 *
 * ENTITY_METHOD(PlayerDie)
 */
entvars_t *g_pevLastInflictor;  // Set in combat.cpp.  Used to pass the damage inflictor for death messages.
								// Better solution:  Add as parameter to all Killed() functions.

void CBasePlayer::Killed( entvars_t *pevAttacker, int iGib )
{
	CSound *pSound;

	// Holster weapon immediately, to allow it to cleanup
	if ( m_pActiveItem )
		m_pActiveItem->Holster( );

	g_pGameRules->PlayerKilled( this, pevAttacker, g_pevLastInflictor );

	if ( m_pTank != NULL )
	{
		m_pTank->Use( this, this, USE_OFF, 0 );
		m_pTank = NULL;
	}

	if (m_pMonitor != NULL )
	{
		m_pMonitor->Use( this, this, USE_RESET, 0 );
		m_pMonitor = NULL;
	}

	if (m_pHoldableItem != NULL )
	{
		DropHoldableItem ();
	}

	// this client isn't going to be thinking for a while, so reset the sound until they respawn
	pSound = CSoundEnt::SoundPointerForIndex( CSoundEnt::ClientSoundIndex( edict() ) );
	{
		if ( pSound )
		{
			pSound->Reset();
		}
	}

	SetAnimation( PLAYER_DIE );
	
	m_flRespawnTimer = 0;

	pev->modelindex = g_ulModelIndexPlayer;    // don't use eyes

	pev->deadflag		= DEAD_DYING;
	pev->movetype		= MOVETYPE_TOSS;
	ClearBits( pev->flags, FL_ONGROUND );
	if (GetAbsVelocity().z < 10)
		ApplyAbsVelocityImpulse( Vector( 0, 0, RANDOM_FLOAT(0,300)));

	// clear out the suit message cache so we don't keep chattering
	SetSuitUpdate(NULL, FALSE, 0);

	// send "health" update message to zero
	m_iClientHealth = 0;
	MESSAGE_BEGIN( MSG_ONE, gmsgHealth, NULL, pev );
		WRITE_BYTE( m_iClientHealth );
	MESSAGE_END();

	// Tell Ammo Hud that the player is dead
	MESSAGE_BEGIN( MSG_ONE, gmsgCurWeapon, NULL, pev );
		WRITE_BYTE(0);
		WRITE_BYTE(0XFF);
		WRITE_BYTE(0xFF);
	MESSAGE_END();

	// reset FOV
	pev->fov = m_iFOV = m_iClientFOV = 0;

	MESSAGE_BEGIN( MSG_ONE, gmsgSetFOV, NULL, pev );
		WRITE_BYTE(0);
	MESSAGE_END();


	// UNDONE: Put this in, but add FFADE_PERMANENT and make fade time 8.8 instead of 4.12
	// UTIL_ScreenFade( edict(), Vector(128,0,0), 6, 15, 255, FFADE_OUT | FFADE_MODULATE );

	if ( ( pev->health < -40 && iGib != GIB_NEVER ) || iGib == GIB_ALWAYS )
	{
		pev->solid			= SOLID_NOT;
		RemoveInventory();
		GibMonster();	// This clears pev->model
		pev->effects |= EF_NODRAW;
		return;
	}

	DeathSound();

	Vector vecAngles = GetAbsAngles();	
	vecAngles.x = 0;
	vecAngles.z = 0;
	SetAbsAngles( vecAngles );

	if( CanRevive( ))
	{
		SetSuitUpdate( const_cast<char *>( SENTENCEG_Lookup( "!HEV_HEAL9", NULL ) >= 0 ? "!HEV_HEAL9" : "!HEV_HEAL7" ), FALSE, SUIT_REPEAT_OK );
		m_flNextRevive = gpGlobals->time + 3.0f;
		return;
	}

	RemoveInventory();
	SetThink( &CBasePlayer::PlayerDeathThink);
	pev->nextthink = gpGlobals->time + 0.1;
}


// Set the activity based on an event or current state
void CBasePlayer::SetAnimation( PLAYER_ANIM playerAnim )
{
	int animDesired;
	float speed;
	char szAnim[64];

	speed = GetAbsVelocity().Length2D();

	if (pev->flags & FL_FROZEN)
	{
		speed = 0;
		playerAnim = PLAYER_IDLE;
	}

	switch (playerAnim) 
	{
	case PLAYER_JUMP:
		m_IdealActivity = ACT_HOP;
		pev->fuser1 = 0.0f;
		break;
	
	case PLAYER_SUPERJUMP:
		m_IdealActivity = ACT_LEAP;
		pev->fuser1 = 0.0f;
		break;
	
	case PLAYER_DIE:
		m_IdealActivity = ACT_DIESIMPLE;
		m_IdealActivity = GetDeathActivity( );
		break;

	case PLAYER_ATTACK1:	
		switch( m_Activity )
		{
		case ACT_HOVER:
		case ACT_SWIM:
		case ACT_HOP:
		case ACT_LEAP:
		case ACT_DIESIMPLE:
			m_IdealActivity = m_Activity;
			break;
		default:
			m_IdealActivity = ACT_RANGE_ATTACK1;
			break;
		}
		break;
	case PLAYER_IDLE:
	case PLAYER_WALK:
		if ( !FBitSet( pev->flags, FL_ONGROUND ) && (m_Activity == ACT_HOP || m_Activity == ACT_LEAP) )	// Still jumping
		{
			m_IdealActivity = m_Activity;
		}
		else if ( pev->waterlevel > 1 )
		{
			if ( speed == 0 )
				m_IdealActivity = ACT_HOVER;
			else
				m_IdealActivity = ACT_SWIM;
		}
		else
		{
			m_IdealActivity = ACT_WALK;
		}
		break;
	}

	switch (m_IdealActivity)
	{
	case ACT_HOVER:
	case ACT_LEAP:
	case ACT_SWIM:
	case ACT_HOP:
	case ACT_DIESIMPLE:
	default:
		if ( m_Activity == m_IdealActivity)
			return;
		m_Activity = m_IdealActivity;

		animDesired = LookupActivity( m_Activity );
		// Already using the desired animation?
		if (pev->sequence == animDesired)
			return;

		pev->gaitsequence = 0;
		pev->sequence		= animDesired;
		pev->frame			= 0;
		ResetSequenceInfo( );
		return;

	case ACT_RANGE_ATTACK1:
		if ( FBitSet( pev->flags, FL_DUCKING ) )	// crouching
			Str_Copy( szAnim, "crouch_shoot_" );
		else
			Str_Copy( szAnim, "ref_shoot_" );
		Str_Append( szAnim, m_szAnimExtention );
		animDesired = LookupSequence( szAnim );
		if (animDesired == -1)
			animDesired = 0;

		if ( pev->sequence != animDesired || !m_fSequenceLoops )
		{
			pev->frame = 0;
		}

		if (!m_fSequenceLoops)
		{
			pev->effects |= EF_NOINTERP;
		}

		m_Activity = m_IdealActivity;

		pev->sequence		= animDesired;
		ResetSequenceInfo( );
		break;

	case ACT_WALK:
		if (m_Activity != ACT_RANGE_ATTACK1 || m_fSequenceFinished)
		{
			if ( FBitSet( pev->flags, FL_DUCKING ) )	// crouching
				Str_Copy( szAnim, "crouch_aim_" );
			else
				Str_Copy( szAnim, "ref_aim_" );
			Str_Append( szAnim, m_szAnimExtention );
			animDesired = LookupSequence( szAnim );
			if (animDesired == -1)
				animDesired = 0;
			m_Activity = ACT_WALK;
		}
		else
		{
			animDesired = pev->sequence;
		}
	}

	if ( FBitSet( pev->flags, FL_DUCKING ) )
	{
		if ( speed == 0)
		{
			pev->gaitsequence	= LookupActivity( ACT_CROUCHIDLE );
			// pev->gaitsequence	= LookupActivity( ACT_CROUCH );
		}
		else
		{
			pev->gaitsequence	= LookupActivity( ACT_CROUCH );
		}
	}
	else if ( speed > 220 )
	{
		pev->gaitsequence	= LookupActivity( ACT_RUN );
	}
	else if (speed > 0)
	{
		pev->gaitsequence	= LookupActivity( ACT_WALK );
	}
	else
	{
		// pev->gaitsequence	= LookupActivity( ACT_WALK );
		pev->gaitsequence	= LookupSequence( "deep_idle" );
	}


	// Already using the desired animation?
	if (pev->sequence == animDesired)
		return;

	//ALERT( at_console, "Set animation to %d\n", animDesired );
	// Reset to first frame of desired animation
	pev->sequence		= animDesired;
	pev->frame			= 0;
	ResetSequenceInfo( );
}

/*
===========
WaterMove
============
*/
#define AIRTIME	12		// lung full of air lasts this many seconds

void CBasePlayer::WaterMove()
{
	int air;

	if (pev->movetype == MOVETYPE_NOCLIP)
		return;

	if (pev->health < 0)
		return;

	// waterlevel 0 - not in water
	// waterlevel 1 - feet in water
	// waterlevel 2 - waist in water
	// waterlevel 3 - head in water

	if (pev->waterlevel != 3) 
	{
		// not underwater
		
		// play 'up for air' sound
		if (pev->air_finished < gpGlobals->time)
			EmitSoundScript( "Player.Undrown" );
		else if (pev->air_finished < gpGlobals->time + 9)
			EmitSoundScript( "Player.EmergeInhale" );

		pev->air_finished = gpGlobals->time + AIRTIME;
		pev->dmg = 2;

		// if we took drowning damage, give it back slowly
		if (m_idrowndmg > m_idrownrestored)
		{
			// set drowning damage bit.  hack - dmg_drownrecover actually
			// makes the time based damage code 'give back' health over time.
			// make sure counter is cleared so we start count correctly.
			
			// NOTE: this actually causes the count to continue restarting
			// until all drowning damage is healed.

			m_bitsDamageType |= DMG_DROWNRECOVER;
			m_bitsDamageType &= ~DMG_DROWN;
			m_rgbTimeBasedDamage[itbd_DrownRecover] = 0;
		}

	}
	else
	{	// fully under water
		// stop restoring damage while underwater
		m_bitsDamageType &= ~DMG_DROWNRECOVER;
		m_rgbTimeBasedDamage[itbd_DrownRecover] = 0;

		if (pev->air_finished < gpGlobals->time)		// drown!
		{
			if (pev->pain_finished < gpGlobals->time)
			{
				// take drowning damage
				pev->dmg += 1;
				if (pev->dmg > 5)
					pev->dmg = 5;
				TakeDamage(VARS(eoNullEntity), VARS(eoNullEntity), pev->dmg, DMG_DROWN);
				pev->pain_finished = gpGlobals->time + 1;
				
				// track drowning damage, give it back when
				// player finally takes a breath

				m_idrowndmg += pev->dmg;
			} 
		}
		else
		{
			m_bitsDamageType &= ~DMG_DROWN;
		}
	}

	if (!pev->waterlevel)
	{
		if (FBitSet(pev->flags, FL_INWATER))
		{       
			ClearBits(pev->flags, FL_INWATER);
		}
		return;
	}
	
	// make bubbles

	air = (int)(pev->air_finished - gpGlobals->time);
	if (pev->waterlevel == 3 && !RANDOM_LONG(0,0x1f) && RANDOM_LONG(0,AIRTIME-1) >= air)
	{
		EmitSoundScript( "Player.UnderwaterExhale" );
	}

	if (pev->watertype == CONTENT_LAVA)		// do damage
	{
		if (pev->dmgtime < gpGlobals->time)
			TakeDamage(VARS(eoNullEntity), VARS(eoNullEntity), 10 * pev->waterlevel, DMG_BURN);
	}
	else if (pev->watertype == CONTENT_SLIME)		// do damage
	{
		pev->dmgtime = gpGlobals->time + 1;
		TakeDamage(VARS(eoNullEntity), VARS(eoNullEntity), 4 * pev->waterlevel, DMG_ACID);
	}
	
	if (!FBitSet(pev->flags, FL_INWATER))
	{
		SetBits(pev->flags, FL_INWATER);
		pev->dmgtime = 0;
	}
}


// TRUE if the player is attached to a ladder
BOOL CBasePlayer::IsOnLadder( void )
{ 
	return ( pev->movetype == MOVETYPE_FLY );
}

void CBasePlayer::PlayerDeathThink(void)
{
	float flForward;

	if (FBitSet(pev->flags, FL_ONGROUND))
	{
		flForward = GetAbsVelocity().Length() - 20;
		if (flForward <= 0)
			SetAbsVelocity( g_vecZero );
		else    
			SetAbsVelocity( flForward * GetAbsVelocity().Normalize() );
	}

	if ( HasWeapons() )
	{
		// we drop the guns here because weapons that have an area effect and can kill their user
		// will sometimes crash coming back from CBasePlayer::Killed() if they kill their owner because the
		// player class sometimes is freed. It's safer to manipulate the weapons once we know
		// we aren't calling into any of their code anymore through the player pointer.
		PackDeadPlayerItems();
	}


	if (pev->modelindex && (!m_fSequenceFinished) && (pev->deadflag == DEAD_DYING))
	{
		StudioFrameAdvance( );

		m_flRespawnTimer += gpGlobals->frametime;	// time instead of frames, otherwise the animation is cut off at high frame rates
		if ( m_flRespawnTimer < 4.0f )   // Animations should be no longer than this
			return;
	}

	// once we're done animating our death and we're on the ground, we want to set movetype to None so our dead body won't do collisions and stuff anymore
	// this prevents a bug where the dead body would go to a player's head if he walked over it while the dead player was clicking their button to respawn
	if ( pev->movetype != MOVETYPE_NONE && FBitSet(pev->flags, FL_ONGROUND) )
		pev->movetype = MOVETYPE_NONE;

	if (pev->deadflag == DEAD_DYING)
		pev->deadflag = DEAD_DEAD;
	
	StopAnimation();

	pev->effects |= EF_NOINTERP;
	pev->framerate = 0.0;

	BOOL fAnyButtonDown = (pev->button & ~IN_SCORE );
	
	// survival: watch the team until it brings this player back
	if( pev->deadflag == DEAD_DEAD && Coop_Survival( ))
	{
		Coop_Spectate( this );
		return;
	}

	// wait for all buttons released
	if (pev->deadflag == DEAD_DEAD)
	{
		if (fAnyButtonDown)
			return;

		if ( g_pGameRules->FPlayerCanRespawn( this ) )
		{
			m_fDeadTime = gpGlobals->time;
			pev->deadflag = DEAD_RESPAWNABLE;
		}
		
		return;
	}

// if the player has been dead for one second longer than allowed by forcerespawn, 
// forcerespawn isn't on. Send the player off to an intermission camera until they 
// choose to respawn.
	if ( g_pGameRules->IsMultiplayer() && ( gpGlobals->time > (m_fDeadTime + 6) ) && !(m_afPhysicsFlags & PFLAG_OBSERVER) )
	{
		// go to dead camera. 
		StartDeathCam();
	}
	
// wait for any button down,  or mp_forcerespawn is set and the respawn time is up
	if (!fAnyButtonDown 
		&& !( g_pGameRules->IsMultiplayer() && forcerespawn.value > 0 && (gpGlobals->time > (m_fDeadTime + 5))) )
		return;

	pev->button = 0;
	m_flRespawnTimer = 0;

	//ALERT(at_console, "Respawn\n");

	respawn( this, !(m_afPhysicsFlags & PFLAG_OBSERVER) );// don't copy a corpse if we're in deathcam.
	pev->nextthink = -1;
}

//=========================================================
// StartDeathCam - find an intermission spot and send the
// player off into observer mode
//=========================================================
void CBasePlayer::StartDeathCam( void )
{
	edict_t *pSpot, *pNewSpot;
	int iRand;

	if ( pev->view_ofs == g_vecZero )
	{
		// don't accept subsequent attempts to StartDeathCam()
		return;
	}

	pSpot = FIND_ENTITY_BY_CLASSNAME( NULL, "info_intermission");	

	if ( !FNullEnt( pSpot ) )
	{
		// at least one intermission spot in the world.
		iRand = RANDOM_LONG( 0, 3 );

		while ( iRand > 0 )
		{
			pNewSpot = FIND_ENTITY_BY_CLASSNAME( pSpot, "info_intermission");
			
			if ( pNewSpot )
			{
				pSpot = pNewSpot;
			}

			iRand--;
		}

		CopyToBodyQue( this );
		StartObserver( pSpot->v.origin, pSpot->v.v_angle );
	}
	else
	{
		// no intermission spot. Push them up in the air, looking down at their corpse
		TraceResult tr;
		CopyToBodyQue( this );
		UTIL_TraceLine( GetAbsOrigin(), GetAbsOrigin() + Vector( 0, 0, 128 ), ignore_monsters, edict(), &tr );
		StartObserver( tr.vecEndPos, UTIL_VecToAngles( tr.vecEndPos - GetAbsOrigin()));
		return;
	}
}

void CBasePlayer::StartObserver( Vector vecPosition, Vector vecViewAngle )
{
	m_afPhysicsFlags |= PFLAG_OBSERVER;

	pev->view_ofs = g_vecZero;
	SetAbsAngles( vecViewAngle );
	SnapEyeAngles( vecViewAngle );
	pev->solid = SOLID_NOT;
	pev->takedamage = DAMAGE_NO;
	pev->movetype = MOVETYPE_NONE;
	pev->modelindex = 0;
	UTIL_SetOrigin( this, vecPosition );
}

// 
// PlayerUse - handles USE keypress
//

CBaseEntity *CBasePlayer::FindUseEntity( void )
{
	CBaseEntity *pObject = NULL;
	CBaseEntity *pClosest = NULL;
	float flMaxDot = VIEW_FIELD_NARROW;
	TraceResult tr;
	Vector vecLOS;
	float flDot;

	UTIL_MakeVectors( pev->v_angle ); // so we know which way we are facing

	// LRC- try to get an exact entity to use.
	// (is this causing "use-buttons-through-walls" problems? Surely not!)
	UTIL_TraceLine( EyePosition(), EyePosition() + (gpGlobals->v_forward * PLAYER_SEARCH_RADIUS), dont_ignore_monsters, edict(), &tr );

	if( tr.pHit )
	{
		pObject = CBaseEntity::Instance( tr.pHit );
		if( !pObject || !(pObject->ObjectCaps() & ( FCAP_IMPULSE_USE|FCAP_CONTINUOUS_USE|FCAP_ONOFF_USE|FCAP_HOLDABLE_ITEM )))
		{
			pObject = NULL;
		}
	}

	if( !pObject ) //LRC- couldn't find a direct solid object to use, try the normal method
	{	
		while(( pObject = UTIL_FindEntityInSphere( pObject, GetAbsOrigin(), PLAYER_SEARCH_RADIUS )) != NULL )
		{
			int caps = pObject->ObjectCaps();
			if( caps & (FCAP_IMPULSE_USE|FCAP_CONTINUOUS_USE|FCAP_ONOFF_USE|FCAP_HOLDABLE_ITEM) && !( caps & FCAP_ONLYDIRECT_USE ))
			{
				// !!!PERFORMANCE- should this check be done on a per case basis AFTER we've determined that
				// this object is actually usable? This dot is being done for every object within PLAYER_SEARCH_RADIUS
				// when player hits the use key. How many objects can be in that area, anyway? (sjb)
				vecLOS = (VecBModelOrigin( pObject->pev ) - EyePosition());
			
				// This essentially moves the origin of the target to the corner nearest the player to test to see 
				// if it's "hull" is in the view cone
				vecLOS = UTIL_ClampVectorToBox( vecLOS, pObject->pev->size * 0.5 );

				if( caps & FCAP_ONLYVISIBLE_USE )
				{
					UTIL_TraceLine( EyePosition(), pObject->Center(), dont_ignore_monsters, edict(), &tr );
					if( tr.flFraction < 1.0f && tr.pHit != pObject->edict( ))
						continue;
				}

				flDot = DotProduct (vecLOS , gpGlobals->v_forward);
				if (flDot > flMaxDot )
				{
					// only if the item is in front of the user
					pClosest = pObject;
					flMaxDot = flDot;
//					ALERT( at_console, "%s : %f\n", STRING( pObject->pev->classname ), flDot );
				}
//				ALERT( at_console, "%s : %f\n", STRING( pObject->pev->classname ), flDot );
			}
		}

		pObject = pClosest;
	}

	return pObject;
}

void CBasePlayer::PlayerUse ( void )
{
	// Was use pressed or released?
	if ( ! ((pev->button | m_afButtonPressed | m_afButtonReleased) & IN_USE) )
		return;

	m_afPhysicsFlags &= ~PFLAG_USING;
	if( IsSuppressed( PLAYER_SUPPRESS_USE ))
		return;

	// Hit Use on a train?
	if ( m_afButtonPressed & IN_USE )
	{
		if( m_bCameraEndsByUse && m_hCamera != NULL )
		{
			m_hCamera->Use( this, this, USE_OFF, 0 );
			return;
		}

		if ( m_pTank != NULL )
		{
			// Stop controlling the tank
			// TODO: Send HUD Update
			m_pTank->Use( this, this, USE_OFF, 0 );
			m_pTank = NULL;
			return;
		}
		else if ( m_pVehicle != NULL )
		{
			// Trying to leave vehicle
			m_pVehicle->Use( this, this, USE_OFF, 0 );
			return;
		}
		else if (m_pMonitor != NULL )
		{
			m_pMonitor->Use( this, this, USE_RESET, 0 );
			m_pMonitor = NULL;
			return;
		}
		else if (m_pHoldableItem != NULL )
		{
			DropHoldableItem ();
			return;
		}
		else
		{
			if ( m_afPhysicsFlags & PFLAG_ONTRAIN )
			{
				m_afPhysicsFlags &= ~PFLAG_ONTRAIN;
				m_iTrain = TRAIN_NEW|TRAIN_OFF;
				m_hDrivenVehicle = NULL;
				return;
			}
			else
			{	// Start controlling the train!
				CBaseEntity *pGround = CBaseEntity::Instance( pev->groundentity );

				if( pGround && FClassnameIs( pGround->pev, "func_vehicle" ) && !(pev->button & IN_JUMP) && FBitSet( pev->flags, FL_ONGROUND )
					&& static_cast<CFuncVehicle *>( pGround )->StartDriving( this ))
				{
					m_hDrivenVehicle = pGround;
					m_afPhysicsFlags |= PFLAG_ONTRAIN;
					m_iTrain = TRAIN_NEW|TRAIN_NEUTRAL;
					return;
				}

				CFuncTrackTrain *pTrain = CFuncTrackTrain::Instance( pev->groundentity );

				if ( pTrain && !(pev->button & IN_JUMP) && FBitSet(pev->flags, FL_ONGROUND) && (pTrain->ObjectCaps() & FCAP_DIRECTIONAL_USE) && pTrain->OnControls( this ))
				{
					m_afPhysicsFlags |= PFLAG_ONTRAIN;
					m_iTrain = TrainSpeed( pTrain->GetSpeed(), pTrain->GetMaxSpeed());

					if( pTrain->IsLockedByMaster( this ))
					{
						m_iTrain = TRAIN_LOCKED;
                                                  }
                                                  else
                                                  {
						if( pTrain->pev->speed == 0 )
							EmitSoundScript( "Player.TrainUse" );
                                                  }
					m_iTrain |= TRAIN_NEW;
					return;
				}
			}
		}
	}

	CBaseEntity *pObject = FindUseEntity();

	// Found an object
	if( pObject )
	{
		//!!!UNDONE: traceline here to prevent USEing buttons through walls			
		int caps = pObject->ObjectCaps();

		if ( m_afButtonPressed & IN_USE )
			EmitSoundScript( "Player.Use" );

		if ( ( (pev->button & IN_USE) && (caps & FCAP_CONTINUOUS_USE) ) ||
			 ( (m_afButtonPressed & IN_USE) && (caps & (FCAP_IMPULSE_USE|FCAP_ONOFF_USE)) ) )
		{
			if ( caps & FCAP_CONTINUOUS_USE )
				m_afPhysicsFlags |= PFLAG_USING;

			pObject->Use( this, this, USE_SET, 1 );
		}
		// UNDONE: Send different USE codes for ON/OFF.  Cache last ONOFF_USE object to send 'off' if you turn away
		else if ( (m_afButtonReleased & IN_USE) && (caps & FCAP_ONOFF_USE) )	// BUGBUG This is an "off" use
		{
			pObject->Use( this, this, USE_SET, 0 );
		}
		else if ( (m_afButtonPressed & IN_USE) && (caps & FCAP_HOLDABLE_ITEM) )
		{
			// picked up the item
			PickHoldableItem( pObject );
		}
	}
	else
	{
		if ( m_afButtonPressed & IN_USE )
			EmitSoundScript( "Player.UseDeny" );
	}
}



void CBasePlayer::Jump()
{
	Vector		vecWallCheckDir;// direction we're tracing a line to find a wall when walljumping
	Vector		vecAdjustedVelocity;
	Vector		vecSpot;
	TraceResult	tr;
	
	if (FBitSet(pev->flags, FL_WATERJUMP) || IsSuppressed( PLAYER_SUPPRESS_JUMP ))
		return;
	
	if (pev->waterlevel >= 2)
	{
		return;
	}

	// jump velocity is sqrt( height * gravity * 2)

	// If this isn't the first frame pressing the jump button, break out.
	if ( !FBitSet( m_afButtonPressed, IN_JUMP ) )
		return;         // don't pogo stick

	if ( !(pev->flags & FL_ONGROUND) || !pev->groundentity )
	{
		return;
	}

// many features in this function use v_forward, so makevectors now.
	UTIL_MakeVectors (GetAbsAngles());

	// ClearBits(pev->flags, FL_ONGROUND);		// don't stairwalk
	
	SetAnimation( PLAYER_JUMP );

	if ( m_fLongJump &&
		(pev->button & IN_DUCK) &&
		( pev->flDuckTime > 0 ) &&
		GetAbsVelocity().Length() > 50 )
	{
		SetAnimation( PLAYER_SUPERJUMP );
	}

	// If you're standing on a conveyor, add it's velocity to yours (for momentum)
	entvars_t *pevGround = VARS(pev->groundentity);
	if ( pevGround && (pevGround->flags & FL_CONVEYOR) )
	{
		ApplyAbsVelocityImpulse( GetBaseVelocity( ));
	}
}

void CBasePlayer::Duck( )
{
	if (pev->button & IN_DUCK) 
	{
		if ( m_IdealActivity != ACT_LEAP )
		{
			SetAnimation( PLAYER_WALK );
		}
	}
}

//
// ID's player as such.
//
int  CBasePlayer::Classify ( void )
{
	return CLASS_PLAYER;
}


void CBasePlayer::AddPoints( int score, BOOL bAllowNegativeScore )
{
	// Positive score always adds
	if ( score < 0 )
	{
		if ( !bAllowNegativeScore )
		{
			if ( pev->frags < 0 )		// Can't go more negative
				return;
			
			if ( -score > pev->frags )	// Will this go negative?
			{
				score = -pev->frags;		// Sum will be 0
			}
		}
	}

	pev->frags += score;

	MESSAGE_BEGIN( MSG_ALL, gmsgScoreInfo );
		WRITE_BYTE( ENTINDEX(edict()) );
		WRITE_SHORT( pev->frags );
		WRITE_SHORT( m_iDeaths );
		WRITE_SHORT( 0 );
		WRITE_SHORT( g_pGameRules->GetTeamIndex( m_szTeamName ) + 1 );
	MESSAGE_END();
}


void CBasePlayer::AddPointsToTeam( int score, BOOL bAllowNegativeScore )
{
	int index = entindex();

	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBaseEntity *pPlayer = UTIL_PlayerByIndex( i );

		if ( pPlayer && i != index )
		{
			if ( g_pGameRules->PlayerRelationship( this, pPlayer ) == GR_TEAMMATE )
			{
				pPlayer->AddPoints( score, bAllowNegativeScore );
			}
		}
	}
}

void CBasePlayer :: TransferReset( void )
{
	// rebuild key-catcheres after changelevel
	// g-cont. may be put in Restore?
	UpdateKeyCatchers();
}

void CBasePlayer :: UpdateKeyCatchers( void )
{
	CBaseEntity *pTarget = UTIL_FindEntityByClassname( NULL, "player_keycatcher" );
	m_iNumKeyCatchers = 0;

	while( pTarget && ( m_iNumKeyCatchers < MAX_KEYCATCHERS ))
	{
		// make sure what key catcher is active
		if( pTarget->pev->button != 0 )
			m_hKeyCatchers[m_iNumKeyCatchers++] = pTarget;
		pTarget = UTIL_FindEntityByClassname( pTarget, "player_keycatcher" );
	}
}

#define CLIMB_SHAKE_FREQUENCY	22	// how many frames in between screen shakes when climbing
#define	MAX_CLIMB_SPEED			200	// fastest vertical climbing speed possible
#define	CLIMB_SPEED_DEC			15	// climbing deceleration rate
#define	CLIMB_PUNCH_X			-7  // how far to 'punch' client X axis when climbing
#define CLIMB_PUNCH_Z			7	// how far to 'punch' client Z axis when climbing

// Snow steps wherever snow lies under the open sky, wet ones while it rains
void CBasePlayer::UpdateWeatherSteps( void )
{
	if( m_flNextWeatherCheck > gpGlobals->time && m_flNextWeatherCheck < gpGlobals->time + 1.0f )
		return;
	m_flNextWeatherCheck = gpGlobals->time + 0.3f;

	bool snow = false;
	int drips = 0;
	weather_state_t weather;
	if( Weather_GetGlobal( weather ))
	{
		snow = weather.snow;
		drips = weather.dripsPerSecond;
	}
	else
	{
		// env_rain which env_rainmodify controls
		CBaseEntity *pRain = UTIL_FindEntityByClassname( NULL, "env_rain" );
		if( pRain )
		{
			snow = pRain->pev->impulse == 1;
			drips = m_iRainDripsPerSecond;
		}
	}

	// it stays when it stops snowing, as the cover the client draws
	if(( snow && drips > 0 ) || ( !m_bSnowCover && Weather_MapStartsSnowy( )))
		m_bSnowCover = true;

	int kind = 0;
	if( CVAR_GET_FLOAT( "sv_weather_footsteps" ) != 0.0f && ( m_bSnowCover || ( !snow && drips > 0 )))
	{
		TraceResult tr;
		const Vector start = GetAbsOrigin();
		UTIL_TraceLine( start, start + Vector( 0, 0, 8192 ), ignore_monsters, edict(), &tr );
		if( UTIL_PointContents( tr.vecEndPos ) == CONTENTS_SKY )
		{
			// the steps in snow come with the data of Opposing Force, converted to ogg when staged
			if( !m_bSnowCover )
				kind = 1;
			else if( fs::FileExists( "sound/player/pl_snow1.wav" ) || fs::FileExists( "sound/player/pl_snow1.ogg" ))
				kind = 2;
		}
	}
	if( kind != m_iWeatherSteps )
	{
		m_iWeatherSteps = kind;
		ALERT( at_aiconsole, "weather steps: %s\n", kind == 2 ? "snow" : ( kind == 1 ? "wet" : "none" ));
	}
	g_engfuncs.pfnSetPhysicsKeyValue( edict(), "wt", va( "%d", kind ));
}

// steps of another material: a zone of env_footsteps before what a trigger has set
void CBasePlayer::UpdateStepMaterial( void )
{
	const string_t material = m_flStepZoneUntil > gpGlobals->time ? m_iszStepZone : m_iszStepSet;
	g_engfuncs.pfnSetPhysicsKeyValue( edict(), "sm", material ? STRING( material ) : "" );
}

void CBasePlayer::PreThink(void)
{
	UpdateWeatherSteps();
	UpdateStepMaterial();
	Weather_UpdateExposure( this );
	int buttonsChanged = (m_afButtonLast ^ pev->button);	// These buttons have changed this frame
	
	// Debounced button codes for pressed/released
	// UNDONE: Do we need auto-repeat?
	m_afButtonPressed =  buttonsChanged & pev->button;		// The changed ones still down are "pressed"
	m_afButtonReleased = buttonsChanged & (~pev->button);	// The ones not down are "released"

	g_pGameRules->PlayerThink( this );

	if ( g_fGameOver )
		return;         // intermission or finale

	for( int i = 0; i < m_iNumKeyCatchers && ( pev->button || buttonsChanged ); i++ )
	{
		if( m_hKeyCatchers[i] != NULL )
		{
			CPlayerKeyCatcher *pCatch = (CPlayerKeyCatcher *)(CBaseEntity *)m_hKeyCatchers[i];
			if( pCatch ) pCatch->CatchButton( this, pev->button, m_afButtonPressed, m_afButtonReleased );
		}
	}

	UTIL_MakeVectors(pev->v_angle);             // is this still used?
	
	ItemPreFrame( );

	WaterMove();

	if ( g_pGameRules && g_pGameRules->FAllowFlashlight() )
		m_iHideHUD &= ~HIDEHUD_FLASHLIGHT;
	else
		m_iHideHUD |= HIDEHUD_FLASHLIGHT;


	// JOHN: checks if new client data (for HUD and view control) needs to be sent to the client
	UpdateClientData();
	
	CheckTimeBasedDamage();

	CheckSuitUpdate();

	if( pev->deadflag >= DEAD_DYING )
	{
		if( m_flNextRevive <= 0.0f )
		{
			PlayerDeathThink();
			return;
		}
		if( m_flNextRevive > gpGlobals->time )
			return;
		Revive();
	}

	if( m_flSpeedOverride > 0.0f )
		pev->maxspeed = GetOverriddenSpeed();
	else if( pev->maxspeed <= 0.0f )
	{
		// the usual speed of the template; a heavy weapon which slows the player counts before it
		const player_template_t *playerTemplate = PlayerTemplate( this );
		if( playerTemplate && playerTemplate->maxSpeed > 0.0f )
			pev->maxspeed = playerTemplate->maxSpeed;
	}
	UpdateStamina();
	UpdateFlicker();

	// So the correct flags get sent to client asap.
	//
	if ( m_afPhysicsFlags & PFLAG_ONTRAIN )
		pev->flags |= FL_ONTRAIN;
	else 
		pev->flags &= ~FL_ONTRAIN;

	//We're on a rope. - Solokiller
	CRope *pRope = GetRope();
	if( IsOnRope() && !pRope )
	{
		// the rope was removed
		SetOnRopeState( false );
		SetIsClimbing( false );
		pev->movetype = MOVETYPE_WALK;
		pev->solid = SOLID_SLIDEBOX;
	}

	if( m_afPhysicsFlags & PFLAG_ONROPE && pRope )
	{
		SetAbsVelocity( g_vecZero );

		const Vector vecAttachPos = pRope->GetAttachedObjectsPosition();

		SetAbsOrigin( vecAttachPos );

		Vector vecForce;

		/*
		//TODO: This causes sideways acceleration that doesn't occur in Op4. - Solokiller
		//TODO: should be IN_MOVERIGHT and IN_MOVELEFT - Solokiller
		if( pev->button & IN_DUCK )
		{
			vecForce.x = gpGlobals->v_right.x;
			vecForce.y = gpGlobals->v_right.y;
			vecForce.z = 0;
			
			pRope->ApplyForceFromPlayer( vecForce );
		}

		if( pev->button & IN_JUMP )
		{
			vecForce.x = -gpGlobals->v_right.x;
			vecForce.y = -gpGlobals->v_right.y;
			vecForce.z = 0;
			pRope->ApplyForceFromPlayer( vecForce );
		}
		*/

		//Determine if any force should be applied to the rope, or if we should move around. - Solokiller
		if( pev->button & ( IN_BACK | IN_FORWARD ) )
		{
			if( ( gpGlobals->v_forward.x * gpGlobals->v_forward.x + 
				gpGlobals->v_forward.y * gpGlobals->v_forward.y - 
				gpGlobals->v_forward.z * gpGlobals->v_forward.z ) <= 0.0 )
			{
				if( m_bIsClimbing )
				{
					const float flDelta = gpGlobals->time - m_flLastClimbTime;
					m_flLastClimbTime = gpGlobals->time;
					if( pev->button & IN_FORWARD )
					{
						if( gpGlobals->v_forward.z < 0.0 )
						{
							if( !pRope->MoveDown( flDelta ) )
							{
								//Let go of the rope, detach. - Solokiller
								pev->movetype = MOVETYPE_WALK;
								pev->solid = SOLID_SLIDEBOX;

								m_afPhysicsFlags &= ~PFLAG_ONROPE;
								pRope->DetachObject();
								SetRope( NULL );
								m_bIsClimbing = false;
							}
						}
						else
						{
							pRope->MoveUp( flDelta );
						}
					}

					if( pev->button & IN_BACK )
					{
						if( gpGlobals->v_forward.z < 0.0 )
						{
							pRope->MoveUp( flDelta );
						}
						else if( !pRope->MoveDown( flDelta ) )
						{
							//Let go of the rope, detach. - Solokiller
							pev->movetype = MOVETYPE_WALK;
							pev->solid = SOLID_SLIDEBOX;
							m_afPhysicsFlags &= ~PFLAG_ONROPE;
							pRope->DetachObject();
							SetRope( NULL );
							m_bIsClimbing = false;
						}
					}
				}
				else
				{
					m_bIsClimbing = true;
					m_flLastClimbTime = gpGlobals->time;
				}
			}
			else
			{
				vecForce.x = gpGlobals->v_forward.x;
				vecForce.y = gpGlobals->v_forward.y;
				vecForce.z = 0.0;
				if( pev->button & IN_BACK )
				{
					vecForce.x = -gpGlobals->v_forward.x;
					vecForce.y = -gpGlobals->v_forward.y;
					vecForce.z = 0;
				}
				pRope->ApplyForceFromPlayer( vecForce );
				m_bIsClimbing = false;
			}
		}
		else
		{
			m_bIsClimbing = false;
		}

		if( m_afButtonPressed & IN_JUMP )
		{
			//We've jumped off the rope, give us some momentum - Solokiller
			pev->movetype = MOVETYPE_WALK;
			pev->solid = SOLID_SLIDEBOX;
			this->m_afPhysicsFlags &= ~PFLAG_ONROPE;

			Vector vecDir = gpGlobals->v_up * 165.0 + gpGlobals->v_forward * 150.0;

			Vector vecVelocity = pRope->GetAttachedObjectsVelocity() * 2;

			vecVelocity = vecVelocity.Normalize();

			vecVelocity = vecVelocity * 200;

			SetAbsVelocity( vecVelocity + vecDir );

			pRope->DetachObject();
			SetRope( NULL );
			m_bIsClimbing = false;
		}
		return;
	}

	// Train speed control
	if (( m_afPhysicsFlags & PFLAG_ONTRAIN ) && m_hDrivenVehicle != NULL )
	{
		CFuncVehicle *pVehicle = static_cast<CFuncVehicle *>( (CBaseEntity *)m_hDrivenVehicle );

		if( pev->button & IN_JUMP )
		{
			m_afPhysicsFlags &= ~PFLAG_ONTRAIN;
			m_iTrain = TRAIN_NEW|TRAIN_OFF;
			m_hDrivenVehicle = NULL;
		}
		else
		{
			pVehicle->Drive( this );
			SetAbsVelocity( g_vecZero );

			const int gear = TrainSpeed( (int)pVehicle->GetDriveSpeed(), (int)pVehicle->GetTopSpeed( ));
			if( gear != ( m_iTrain & ~( TRAIN_ACTIVE|TRAIN_NEW )))
				m_iTrain = gear | TRAIN_ACTIVE | TRAIN_NEW;
		}
	}
	else if ( m_afPhysicsFlags & PFLAG_ONTRAIN )
	{
		CFuncTrackTrain *pTrain = CFuncTrackTrain::Instance( pev->groundentity );
		float vel;
		
		if ( !pTrain )
		{
			TraceResult trainTrace;
			// Maybe this is on the other side of a level transition
			UTIL_TraceLine( GetAbsOrigin(), GetAbsOrigin() + Vector(0,0,-38), ignore_monsters, edict(), &trainTrace );

			// HACKHACK - Just look for the func_tracktrain classname
			if ( trainTrace.flFraction != 1.0 && trainTrace.pHit )
			pTrain = CFuncTrackTrain::Instance( trainTrace.pHit );

			if ( !pTrain || !(pTrain->ObjectCaps() & FCAP_DIRECTIONAL_USE) || !pTrain->OnControls( this ))
			{
				//ALERT( at_error, "In train mode with no train!\n" );
				m_afPhysicsFlags &= ~PFLAG_ONTRAIN;
				m_iTrain = TRAIN_NEW|TRAIN_OFF;
				return;
			}
		}
		else if ( !FBitSet( pev->flags, FL_ONGROUND ) || FBitSet( pTrain->pev->spawnflags, SF_TRACKTRAIN_NOCONTROL ) || (pev->button & (IN_MOVELEFT|IN_MOVERIGHT) ) )
		{
			// Turn off the train if you jump, strafe, or the train controls go dead
			m_afPhysicsFlags &= ~PFLAG_ONTRAIN;
			m_iTrain = TRAIN_NEW|TRAIN_OFF;
			return;
		}

		SetAbsVelocity( g_vecZero );
		vel = 0;
		if ( m_afButtonPressed & IN_FORWARD )
		{
			vel = 1;
			pTrain->Use( this, this, USE_SET, (float)vel );
		}
		else if ( m_afButtonPressed & IN_BACK )
		{
			vel = -1;
			pTrain->Use( this, this, USE_SET, (float)vel );
		}

		if (vel)
		{
			if( pTrain->IsLockedByMaster( this ))
			{
				m_iTrain = TRAIN_LOCKED;
			}
			else
			{
				m_iTrain = TrainSpeed(pTrain->GetSpeed(), pTrain->GetMaxSpeed());
			}
			m_iTrain |= TRAIN_ACTIVE|TRAIN_NEW;
		}

	} else if (m_iTrain & TRAIN_ACTIVE)
		m_iTrain = TRAIN_NEW; // turn off train

	if (pev->button & IN_JUMP)
	{
		// If on a ladder, jump off the ladder
		// else Jump
		Jump();
	}


	// If trying to duck, already ducked, or in the process of ducking
	if ((pev->button & IN_DUCK) || FBitSet(pev->flags,FL_DUCKING) || (m_afPhysicsFlags & PFLAG_DUCKING) )
		Duck();

	if ( !FBitSet ( pev->flags, FL_ONGROUND ) )
	{
		m_flFallVelocity = -GetAbsVelocity().z;
	}

	// StudioFrameAdvance( );//!!!HACKHACK!!! Can't be hit by traceline when not animating?

	// Clear out ladder pointer
	m_hEnemy = NULL;

	if ( m_afPhysicsFlags & PFLAG_ONBARNACLE )
	{
		SetAbsVelocity( g_vecZero );
	}

	if (m_pHoldableItem != NULL)
		UpdateHoldableItem ();
}
/* Time based Damage works as follows: 
	1) There are several types of timebased damage:

		#define DMG_PARALYZE		(1 << 14)	// slows affected creature down
		#define DMG_NERVEGAS		(1 << 15)	// nerve toxins, very bad
		#define DMG_POISON			(1 << 16)	// blood poisioning
		#define DMG_RADIATION		(1 << 17)	// radiation exposure
		#define DMG_DROWNRECOVER	(1 << 18)	// drown recovery
		#define DMG_ACID			(1 << 19)	// toxic chemicals or acid burns
		#define DMG_SLOWBURN		(1 << 20)	// in an oven
		#define DMG_SLOWFREEZE		(1 << 21)	// in a subzero freezer

	2) A new hit inflicting tbd restarts the tbd counter - each monster has an 8bit counter,
		per damage type. The counter is decremented every second, so the maximum time 
		an effect will last is 255/60 = 4.25 minutes.  Of course, staying within the radius
		of a damaging effect like fire, nervegas, radiation will continually reset the counter to max.

	3) Every second that a tbd counter is running, the player takes damage.  The damage
		is determined by the type of tdb.  
			Paralyze		- 1/2 movement rate, 30 second duration.
			Nervegas		- 5 points per second, 16 second duration = 80 points max dose.
			Poison			- 2 points per second, 25 second duration = 50 points max dose.
			Radiation		- 1 point per second, 50 second duration = 50 points max dose.
			Drown			- 5 points per second, 2 second duration.
			Acid/Chemical	- 5 points per second, 10 second duration = 50 points max.
			Burn			- 10 points per second, 2 second duration.
			Freeze			- 3 points per second, 10 second duration = 30 points max.

	4) Certain actions or countermeasures counteract the damaging effects of tbds:

		Armor/Heater/Cooler - Chemical(acid),burn, freeze all do damage to armor power, then to body
							- recharged by suit recharger
		Air In Lungs		- drowning damage is done to air in lungs first, then to body
							- recharged by poking head out of water
							- 10 seconds if swiming fast
		Air In SCUBA		- drowning damage is done to air in tanks first, then to body
							- 2 minutes in tanks. Need new tank once empty.
		Radiation Syringe	- Each syringe full provides protection vs one radiation dosage
		Antitoxin Syringe	- Each syringe full provides protection vs one poisoning (nervegas or poison).
		Health kit			- Immediate stop to acid/chemical, fire or freeze damage.
		Radiation Shower	- Immediate stop to radiation damage, acid/chemical or fire damage.
		
	
*/

// If player is taking time based damage, continue doing damage to player -
// this simulates the effect of being poisoned, gassed, dosed with radiation etc -
// anything that continues to do damage even after the initial contact stops.
// Update all time based damage counters, and shut off any that are done.

// The m_bitsDamageType bit MUST be set if any damage is to be taken.
// This routine will detect the initial on value of the m_bitsDamageType
// and init the appropriate counter.  Only processes damage every second.

//#define PARALYZE_DURATION	30		// number of 2 second intervals to take damage
//#define PARALYZE_DAMAGE		0.0		// damage to take each 2 second interval

//#define NERVEGAS_DURATION	16
//#define NERVEGAS_DAMAGE		5.0

//#define POISON_DURATION		25
//#define POISON_DAMAGE		2.0

//#define RADIATION_DURATION	50
//#define RADIATION_DAMAGE	1.0

//#define ACID_DURATION		10
//#define ACID_DAMAGE			5.0

//#define SLOWBURN_DURATION	2
//#define SLOWBURN_DAMAGE		1.0

//#define SLOWFREEZE_DURATION	1.0
//#define SLOWFREEZE_DAMAGE	3.0

/* */


void CBasePlayer::CheckTimeBasedDamage() 
{
	int i;
	BYTE bDuration = 0;

	static float gtbdPrev = 0.0;

	if (!(m_bitsDamageType & DMG_TIMEBASED))
		return;

	// only check for time based damage approx. every 2 seconds
	if (abs(gpGlobals->time - m_tbdPrev) < 2.0)
		return;
	
	m_tbdPrev = gpGlobals->time;

	for (i = 0; i < CDMG_TIMEBASED; i++)
	{
		// make sure bit is set for damage type
		if (m_bitsDamageType & (DMG_PARALYZE << i))
		{
			switch (i)
			{
			case itbd_Paralyze:
				// UNDONE - flag movement as half-speed
				bDuration = PARALYZE_DURATION;
				break;
			case itbd_NerveGas:
//				TakeDamage(pev, pev, NERVEGAS_DAMAGE, DMG_GENERIC);	
				bDuration = NERVEGAS_DURATION;
				break;
			case itbd_Poison:
				TakeDamage(pev, pev, POISON_DAMAGE, DMG_GENERIC);
				bDuration = POISON_DURATION;
				break;
			case itbd_Radiation:
//				TakeDamage(pev, pev, RADIATION_DAMAGE, DMG_GENERIC);
				bDuration = RADIATION_DURATION;
				break;
			case itbd_DrownRecover:
				// NOTE: this hack is actually used to RESTORE health
				// after the player has been drowning and finally takes a breath
				if (m_idrowndmg > m_idrownrestored)
				{
					int idif = Q_min(m_idrowndmg - m_idrownrestored, 10);

					TakeHealth(idif, DMG_GENERIC);
					m_idrownrestored += idif;
				}
				bDuration = 4;	// get up to 5*10 = 50 points back
				break;
			case itbd_Acid:
//				TakeDamage(pev, pev, ACID_DAMAGE, DMG_GENERIC);
				bDuration = ACID_DURATION;
				break;
			case itbd_SlowBurn:
//				TakeDamage(pev, pev, SLOWBURN_DAMAGE, DMG_GENERIC);
				bDuration = SLOWBURN_DURATION;
				break;
			case itbd_SlowFreeze:
//				TakeDamage(pev, pev, SLOWFREEZE_DAMAGE, DMG_GENERIC);
				bDuration = SLOWFREEZE_DURATION;
				break;
			default:
				bDuration = 0;
			}

			const bool isPoison = i == itbd_NerveGas || i == itbd_Poison;
			const float protectedUntil = isPoison ? m_flAntidoteEnd : i == itbd_Radiation ? m_flRadcanEnd : 0.0f;
			if( protectedUntil > gpGlobals->time )
			{
				m_rgbTimeBasedDamage[i] = 0;
				m_bitsDamageType &= ~( DMG_PARALYZE << i );
				continue;
			}

			if (m_rgbTimeBasedDamage[i])
			{
				if( i == itbd_Radiation && m_rgbTimeBasedDamage[i] < RADIATION_DURATION && m_iRadcans > 0 )
				{
					m_rgbTimeBasedDamage[i] = 0;
					m_iRadcans--;
					m_flRadcanEnd = gpGlobals->time + SkillValue( "antirad_time" );
					SetSuitUpdate( "!HEV_HEAL5", FALSE, SUIT_REPEAT_OK );
					EmitSoundScript( "Player.AntiradUse" );
				}

				// use up an antitoxin on poison or nervegas after a few seconds of damage					
				if (((i == itbd_NerveGas) && (m_rgbTimeBasedDamage[i] < NERVEGAS_DURATION)) ||
					((i == itbd_Poison)   && (m_rgbTimeBasedDamage[i] < POISON_DURATION)))
				{
					if (m_rgItems[ITEM_ANTIDOTE])
					{
						m_rgbTimeBasedDamage[i] = 0;
						m_rgItems[ITEM_ANTIDOTE]--;
						m_flAntidoteEnd = gpGlobals->time + SkillValue( "antidote_time" );
						SetSuitUpdate("!HEV_HEAL4", FALSE, SUIT_REPEAT_OK);
					}
				}


				// decrement damage duration, detect when done.
				if (!m_rgbTimeBasedDamage[i] || --m_rgbTimeBasedDamage[i] == 0)
				{
					m_rgbTimeBasedDamage[i] = 0;
					// if we're done, clear damage bits
					m_bitsDamageType &= ~(DMG_PARALYZE << i);	
				}
			}
			else
				// first time taking this damage type - init damage duration
				m_rgbTimeBasedDamage[i] = bDuration;
		}
	}
}

/*
================
CheckPowerups

Check for turning off powerups

GLOBALS ASSUMED SET:  g_ulModelIndexPlayer
================
*/
	static void
CheckPowerups(entvars_t *pev)
{
	if (pev->health <= 0)
		return;

	pev->modelindex = g_ulModelIndexPlayer;    // don't use eyes
}


//=========================================================
// UpdatePlayerSound - updates the position of the player's
// reserved sound slot in the sound list.
//=========================================================
void CBasePlayer :: UpdatePlayerSound ( void )
{
	int iBodyVolume;
	int iVolume;
	CSound *pSound;

	pSound = CSoundEnt::SoundPointerForIndex( CSoundEnt :: ClientSoundIndex( edict() ) );

	if ( !pSound )
	{
		ALERT ( at_console, "Client lost reserved sound!\n" );
		return;
	}

	pSound->m_iType = bits_SOUND_NONE;

	// now calculate the best target volume for the sound. If the player's weapon
	// is louder than his body/movement, use the weapon volume, else, use the body volume.
	
	if ( FBitSet ( pev->flags, FL_ONGROUND ) )
	{	
		iBodyVolume = GetAbsVelocity().Length(); 

		// clamp the noise that can be made by the body, in case a push trigger,
		// weapon recoil, or anything shoves the player abnormally fast. 
		if ( iBodyVolume > 512 )
		{
			iBodyVolume = 512;
		}
	}
	else
	{
		iBodyVolume = 0;
	}

	if ( pev->button & IN_JUMP )
	{
		iBodyVolume += 100;
	}

	// convert player move speed and actions into sound audible by monsters.
	if ( m_iWeaponVolume > iBodyVolume )
	{
		m_iTargetVolume = m_iWeaponVolume;

		// OR in the bits for COMBAT sound if the weapon is being louder than the player. 
		pSound->m_iType |= bits_SOUND_COMBAT;
	}
	else
	{
		m_iTargetVolume = iBodyVolume;
	}

	// decay weapon volume over time so bits_SOUND_COMBAT stays set for a while
	m_iWeaponVolume -= 250 * gpGlobals->frametime;
	if ( m_iWeaponVolume < 0 )
	{
		iVolume = 0;
	}


	// if target volume is greater than the player sound's current volume, we paste the new volume in 
	// immediately. If target is less than the current volume, current volume is not set immediately to the
	// lower volume, rather works itself towards target volume over time. This gives monsters a much better chance
	// to hear a sound, especially if they don't listen every frame.
	iVolume = pSound->m_iVolume;

	if ( m_iTargetVolume > iVolume )
	{
		iVolume = m_iTargetVolume;
	}
	else if ( iVolume > m_iTargetVolume )
	{
		iVolume -= 250 * gpGlobals->frametime;

		if ( iVolume < m_iTargetVolume )
		{
			iVolume = 0;
		}
	}

	if ( m_fNoPlayerSound )
	{
		// debugging flag, lets players move around and shoot without monsters hearing.
		iVolume = 0;
	}

	if ( gpGlobals->time > m_flStopExtraSoundTime )
	{
		// since the extra sound that a weapon emits only lasts for one client frame, we keep that sound around for a server frame or two 
		// after actual emission to make sure it gets heard.
		m_iExtraSoundTypes = 0;
	}

	if ( pSound )
	{
		pSound->m_vecOrigin = GetAbsOrigin();
		pSound->m_iType |= ( bits_SOUND_PLAYER | m_iExtraSoundTypes );
		pSound->m_iVolume = iVolume;
	}

	// keep track of virtual muzzle flash
	m_iWeaponFlash -= 256 * gpGlobals->frametime;
	if (m_iWeaponFlash < 0)
		m_iWeaponFlash = 0;
}


void CBasePlayer::UpdatePlayerTimers()
{
	m_flNextAttack -= gpGlobals->frametime;
	if ( m_flNextAttack < -0.001 )
		m_flNextAttack = -0.001;
}

void CBasePlayer::UpdateWeaponTimers()
{
	for (int i = 0; i < MAX_ITEM_TYPES; i++)
	{
		CBasePlayerItem *pPlayerItem = m_rgpPlayerItems[i];
		if (pPlayerItem)
		{
			while (pPlayerItem)
			{
				CBasePlayerWeapon *gun = (CBasePlayerWeapon *)pPlayerItem->GetWeaponPtr();
				CBaseWeaponContext *ctx = gun->m_pWeaponContext.get();

				if (gun && ctx->UsePredicting())
				{
					ctx->m_flNextPrimaryAttack = std::max(ctx->m_flNextPrimaryAttack - gpGlobals->frametime, -1.0f);
					ctx->m_flNextSecondaryAttack = std::max(ctx->m_flNextSecondaryAttack - gpGlobals->frametime, -0.001f);

					if (ctx->m_flTimeWeaponIdle != 1000)
					{
						ctx->m_flTimeWeaponIdle = std::max(ctx->m_flTimeWeaponIdle - gpGlobals->frametime, -0.001f);
					}

					ctx->UpdateTimers(gpGlobals->frametime);
					if (ctx->IsTemplate())
					{
						// has its own timers only
					}
					else if (ctx->m_iId == WEAPON_EGON)
					{
						CEgonWeaponContext *pEgon = ctx->As<CEgonWeaponContext>();
						if (pEgon->m_flAttackCooldown != 1000)
						{
							pEgon->m_flAttackCooldown = std::max(pEgon->m_flAttackCooldown - gpGlobals->frametime, -0.001f);
						}
					}
					else if (ctx->m_iId == WEAPON_GAUSS)
					{
						CGaussWeaponContext *pGauss = ctx->As<CGaussWeaponContext>();
						if (pGauss->m_flNextAmmoBurn != 1000) {
							pGauss->m_flNextAmmoBurn = std::max(pGauss->m_flNextAmmoBurn - gpGlobals->frametime, -0.001f);
						}
						if (pGauss->m_flAmmoStartCharge != 1000) {
							pGauss->m_flAmmoStartCharge = std::max(pGauss->m_flAmmoStartCharge - gpGlobals->frametime, -0.001f);
						}
					}
				}
				pPlayerItem = pPlayerItem->m_pNext;
			}
		}
	}
}

void CBasePlayer::PostThink()
{
	GlowShellUpdate();
	if ( g_fGameOver )
		return;         // intermission or finale

	if (!IsAlive())
		return;

	// update player variables for parent system
	SetAbsAngles( pev->angles );
	SetAbsOrigin( pev->origin );
	SetAbsVelocity( pev->velocity );

	WorldPhysic->MoveCharacter( this );

	AI_RecordTrail( this );

	// Handle Tank controlling
	if ( m_pTank != NULL )
	{
		if ( m_pTank->OnControls( this ) && !pev->weaponmodel )
		{
		}
		else
		{	// they've moved off the platform
			m_pTank->Use( this, this, USE_OFF, 0 );
			m_pTank = NULL;
		}
	}

	if ( m_pMonitor != NULL )
	{
		if ( !m_pMonitor->OnControls( this ))
		{	
			// they've moved off the platform
			m_pMonitor->Use( this, this, USE_RESET, 0 );
			m_pMonitor = NULL;
		}
	}

// do weapon stuff
	ItemPostFrame();

// check to see if player landed hard enough to make a sound
// falling farther than half of the maximum safe distance, but not as far a max safe distance will
// play a bootscrape sound, and no damage will be inflicted. Fallling a distance shorter than half
// of maximum safe distance will make no sound. Falling farther than max safe distance will play a 
// fallpain sound, and damage will be inflicted based on how far the player fell

	if ( (FBitSet(pev->flags, FL_ONGROUND)) && (pev->health > 0) && m_flFallVelocity >= PLAYER_FALL_PUNCH_THRESHHOLD )
	{
		// ALERT ( at_console, "%f\n", m_flFallVelocity );

		if (pev->watertype == CONTENT_WATER)
		{
			// Did he hit the world or a non-moving entity?
			// BUG - this happens all the time in water, especially when 
			// BUG - water has current force
			// if ( !pev->groundentity || VARS(pev->groundentity)->velocity.z == 0 )
				// EMIT_SOUND(ENT(pev), CHAN_BODY, "player/pl_wade1.wav", 1, ATTN_NORM);
		}
		else if ( m_flFallVelocity > PLAYER_MAX_SAFE_FALL_SPEED )
		{// after this point, we start doing damage
			
			float flFallDamage = m_fSafeFall ? 0.0f : g_pGameRules->FlPlayerFallDamage( this );

			if ( flFallDamage > pev->health )
			{//splat
				// note: play on item channel because we play footstep landing on body channel
				EmitSoundScript( "Player.FallBodySplat" );
			}

			if ( flFallDamage > 0 )
			{
				TakeDamage(VARS(eoNullEntity), VARS(eoNullEntity), flFallDamage, DMG_FALL ); 
				pev->punchangle.x = 0;
			}
		}

		if ( IsAlive() )
		{
			SetAnimation( PLAYER_WALK );
		}
	}

	if (FBitSet(pev->flags, FL_ONGROUND))
	{		
		if (m_flFallVelocity > 64 && !g_pGameRules->IsMultiplayer())
		{
			CSoundEnt::InsertSound ( bits_SOUND_PLAYER, GetAbsOrigin(), m_flFallVelocity, 0.2 );
			// ALERT( at_console, "fall %f\n", m_flFallVelocity );
		}
		m_flFallVelocity = 0;
		m_fSafeFall = FALSE;
	}

	// select the proper animation for the player character	
	if ( IsAlive() )
	{
		if (!GetAbsVelocity().x && !GetAbsVelocity().y)
			SetAnimation( PLAYER_IDLE );
		else if ((GetAbsVelocity().x || GetAbsVelocity().y) && (FBitSet(pev->flags, FL_ONGROUND)))
			SetAnimation( PLAYER_WALK );
		else if (pev->waterlevel > 1)
			SetAnimation( PLAYER_WALK );
	}

	// calc gait animation
	StudioGaitFrameAdvance( );

	// calc player animation
	StudioFrameAdvance( );

	CheckPowerups(pev);

	UpdatePlayerSound();
	UpdatePlayerTimers();
	UpdateWeaponTimers();

	// Track button info so we can detect 'pressed' and 'released' buttons next frame
	m_afButtonLast = pev->button;
}

// checks if the spot is clear of players
BOOL IsSpawnPointValid( CBaseEntity *pPlayer, CBaseEntity *pSpot )
{
	CBaseEntity *ent = NULL;

	if( !pSpot->IsTriggered( pPlayer ))
	{
		return FALSE;
	}

	while(( ent = UTIL_FindEntityInSphere( ent, pSpot->GetAbsOrigin(), 128 )) != NULL )
	{
		// if ent is a client, don't spawn on 'em
		if( ent->IsPlayer() && ent != pPlayer )
			return FALSE;
	}

	return TRUE;
}


// whether another player lives where this one would appear
static bool IsSpawnPointOccupied( CBaseEntity *pPlayer, CBaseEntity *pSpot )
{
	CBaseEntity *ent = NULL;
	while(( ent = UTIL_FindEntityInSphere( ent, pSpot->GetAbsOrigin(), 64 )) != NULL )
	{
		if( ent->IsPlayer() && ent != pPlayer && ent->IsAlive( ))
			return true;
	}
	return false;
}

DLL_GLOBAL CBaseEntity	*g_pLastSpawn;

/*
============
EntSelectSpawnPoint

Returns the entity to spawn at

USES AND SETS GLOBAL g_pLastSpawn
============
*/
edict_t *EntSelectSpawnPoint( CBaseEntity *pPlayer )
{
	CBaseEntity *pSpot;
	edict_t		*player;

	player = pPlayer->edict();

// choose a info_player_deathmatch point
	if (g_pGameRules->IsCoOp())
	{
		// the next one on which nobody stands, all used once: from the first one again
		CBaseEntity *pNext = UTIL_FindEntityByClassname( g_pLastSpawn, "info_player_coop" );
		if ( FNullEnt( pNext ))
			pNext = UTIL_FindEntityByClassname( NULL, "info_player_coop" );

		if ( !FNullEnt( pNext ))
		{
			pSpot = pNext;
			do
			{
				if ( !IsSpawnPointOccupied( pPlayer, pSpot ))
					goto ReturnSpot;
				pSpot = UTIL_FindEntityByClassname( pSpot, "info_player_coop" );
				if ( FNullEnt( pSpot ))
					pSpot = UTIL_FindEntityByClassname( NULL, "info_player_coop" );
			} while ( pSpot != pNext );

			pSpot = pNext;	// all of them are taken
			goto ReturnSpot;
		}
		pSpot = UTIL_FindEntityByClassname( g_pLastSpawn, "info_player_start");
		if ( !FNullEnt(pSpot) ) 
			goto ReturnSpot;
	}
	else if ( g_pGameRules->IsDeathmatch() )
	{
		pSpot = g_pLastSpawn;
		// Randomize the start spot
		for ( int i = RANDOM_LONG(1,5); i > 0; i-- )
			pSpot = UTIL_FindEntityByClassname( pSpot, "info_player_deathmatch" );
		if ( FNullEnt( pSpot ) )  // skip over the null point
			pSpot = UTIL_FindEntityByClassname( pSpot, "info_player_deathmatch" );

		CBaseEntity *pFirstSpot = pSpot;

		do 
		{
			if ( pSpot )
			{
				// check if pSpot is valid
				if ( IsSpawnPointValid( pPlayer, pSpot ) )
				{
					if ( pSpot->GetAbsOrigin() == g_vecZero )
					{
						pSpot = UTIL_FindEntityByClassname( pSpot, "info_player_deathmatch" );
						continue;
					}

					// if so, go to pSpot
					goto ReturnSpot;
				}
			}
			// increment pSpot
			pSpot = UTIL_FindEntityByClassname( pSpot, "info_player_deathmatch" );
		} while ( pSpot != pFirstSpot ); // loop if we're not back to the start

		// we haven't found a place to spawn yet,  so kill any guy at the first spawn point and spawn there
		if ( !FNullEnt( pSpot ) )
		{
			CBaseEntity *ent = NULL;
			while(( ent = UTIL_FindEntityInSphere( ent, pSpot->GetAbsOrigin(), 128 )) != NULL )
			{
				// if ent is a client, kill em (unless they are ourselves)
				if ( ent->IsPlayer() && !(ent->edict() == player) )
					ent->TakeDamage( VARS(INDEXENT(0)), VARS(INDEXENT(0)), 300, DMG_GENERIC );
			}
			goto ReturnSpot;
		}
	}

	// If startspot is set, (re)spawn there.
	if ( FStringNull( gpGlobals->startspot ) || !strlen(STRING(gpGlobals->startspot)))
	{
		pSpot = UTIL_FindEntityByClassname(NULL, "info_player_start");
		if ( !FNullEnt(pSpot) )
			goto ReturnSpot;
	}
	else
	{
		pSpot = UTIL_FindEntityByTargetname( NULL, STRING(gpGlobals->startspot) );
		if ( !FNullEnt(pSpot) )
			goto ReturnSpot;
	}

ReturnSpot:
	if ( FNullEnt( pSpot ) )
	{
		ALERT(at_error, "PutClientInServer: no info_player_start on level");
		return INDEXENT(0);
	}

	g_pLastSpawn = pSpot;
	return pSpot->edict();
}

void CBasePlayer::ApplyPlayerTemplate( string_t name )
{
	// sounds and visuals of the previous template are given up as well
	const player_template_t *previous = PlayerTemplate( this );
	m_iszPlayerTemplate = name;
	const player_template_t *next = PlayerTemplate( this );

	if( next && !next->entTemplate.empty( ))
		m_iszTemplate = ALLOC_STRING( next->entTemplate.c_str());
	else if( previous && !previous->entTemplate.empty( ))
		m_iszTemplate = iStringNull;

	if( previous != next )
		pev->maxspeed = 0.0f;	// set again in PreThink

	if( next && next->suitSentences && !*next->suitSentences )
	{
		for( int i = 0; i < CSUITPLAYLIST; i++ )
			m_rgSuitPlayList[i] = 0;
		m_flSuitUpdate = 0.0f;
	}

	if( m_fGameHUDInitialized )
		SendHudColors();
}

void CBasePlayer::SendHudColors( void )
{
	const player_template_t *source = PlayerTemplate( this );
	const std::optional<std::array<int, 3>> none;
	const std::optional<std::array<int, 3>> *colors[3] =
	{
		source ? &source->hudColor : &none,
		source ? &source->hudColorNoSuit : &none,
		source ? &source->hudColorCritical : &none,
	};

	MESSAGE_BEGIN( MSG_ONE, gmsgHudColors, NULL, pev );
		// which of the colors count, and whether the HUD shows without the suit
		WRITE_BYTE(( *colors[0] ? 1 : 0 ) | ( *colors[1] ? 2 : 0 ) | ( *colors[2] ? 4 : 0 ) | ( source && source->hudWithoutSuit ? 8 : 0 ));
		for( const auto *color : colors )
		{
			for( int i = 0; i < 3; i++ )
				WRITE_BYTE( *color ? (**color)[i] : 0 );
		}
	MESSAGE_END();
}

void CBasePlayer::Spawn( void )
{
	pev->classname		= MAKE_STRING("player");
	pev->health		= g_features.player_maxhealth;
	pev->armorvalue		= 0;
	pev->takedamage		= DAMAGE_AIM;
	pev->solid		= SOLID_SLIDEBOX;
	pev->movetype		= MOVETYPE_WALK;
	pev->max_health		= pev->health;
	g_engfuncs.pfnSetClientMaxspeed( edict(), 0.0f );	// a heavy weapon may have slowed the player
	ApplyPlayerTemplate( m_iszPlayerTemplate );
	pev->flags		   &= FL_PROXY;	// keep proxy flag sey by engine
	pev->flags		   |= FL_CLIENT;
	pev->air_finished	= gpGlobals->time + 12;
	pev->dmg			= 2;				// initial water damage
	pev->effects		= 0;
	pev->deadflag		= DEAD_NO;
	pev->dmg_take		= 0;
	pev->dmg_save		= 0;
	pev->friction		= 1.0;
	pev->gravity		= 1.0;
	m_fInXen		= FALSE;
	m_bitsHUDDamage		= -1;
	m_bitsDamageType		= 0;
	m_afPhysicsFlags		= 0;
	m_fLongJump		= FALSE;// no longjump module. 
	m_flNextRevive		= 0;
	m_flAdrenalineEnd		= m_flAntidoteEnd = m_flRadcanEnd = 0;
	m_bFlashlightOn		= false;
	m_flSpeedOverride		= 0;
	m_flStamina		= 100.0f;
	m_flStaminaRest		= 0;
	m_bTired			= false;
	m_flMaxArmor		= m_flArmorStrength = 0;
	pev->maxspeed		= 0;
	SetSuppressed( 0 );
	m_iInCarState		= VEHICLE_INACTIVE;

	pev->targetname		= MAKE_STRING( "*player" );

	m_iRainDripsPerSecond = 0;
	m_flRainWindX = 0;
	m_flRainWindY = 0;
	m_flRainRandX = 0;
	m_flRainRandY = 0;
	m_iRainIdealDripsPerSecond = 0;
	m_flRainIdealWindX = 0;
	m_flRainIdealWindY = 0;
	m_flRainIdealRandX = 0;
	m_flRainIdealRandY = 0;
	m_flRainEndFade = 0;
	m_flRainNextFadeUpdate = 0;
	m_flColdExposure = m_flSandExposure = 0.0f;

	g_engfuncs.pfnSetPhysicsKeyValue( edict(), "slj", "0" );
	g_engfuncs.pfnSetPhysicsKeyValue( edict(), "hl", "1" );
	g_engfuncs.pfnSetPhysicsKeyValue( edict(), "incar", "0" );

	pev->fov = m_iFOV				= 0;// init field of view.
	m_iClientFOV		= -1; // make sure fov reset is sent
	memset( m_iClientWeapons, -1, MAX_WEAPON_BYTES );

	m_flNextDecalTime	= 0;// let this player decal as soon as he spawns.

	m_flgeigerDelay = gpGlobals->time + 2.0;	// wait a few seconds until user-defined message registrations
												// are recieved by all clients
	
	m_flTimeStepSound	= 0;
	m_iStepLeft = 0;
	m_flFieldOfView		= 0.5;// some monsters use this to determine whether or not the player is looking at them.

	m_bloodColor	= BLOOD_COLOR_RED;
	m_flNextAttack	= gpGlobals->time;
	StartSneaking();

	m_iFlashBattery = 99;
	m_flFlashLightTime = 1; // force first message
	m_iClientSndRoomtype = -1;

// dont let uninitialized value here hurt the player
	m_flFallVelocity = 0;

	g_pGameRules->SetDefaultPlayerTeam( this );
	g_pGameRules->GetPlayerSpawnSpot( this );

	SET_MODEL(ENT(pev), "models/player.mdl");
	g_ulModelIndexPlayer = pev->modelindex;

	pev->sequence = LookupActivity( ACT_IDLE );

	if ( FBitSet(pev->flags, FL_DUCKING) ) 
		UTIL_SetSize(pev, VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX);
	else
		UTIL_SetSize(pev, VEC_HULL_MIN, VEC_HULL_MAX);

	pev->view_ofs = VEC_VIEW;
	Precache();
	m_HackedGunPos		= Vector( 0, 32, 0 );

	if ( m_iPlayerSound == SOUNDLIST_EMPTY )
	{
		ALERT ( at_console, "Couldn't alloc player sound slot!\n" );
	}

	m_fNoPlayerSound = FALSE;// normal sound behavior.

	m_pLastItem = NULL;
	m_fInitHUD = TRUE;
	m_iClientHideHUD = -1;  // force this to be recalculated
	m_fWeapon = FALSE;
	m_pClientActiveItem = NULL;
	m_iClientBattery = -1;
	m_iClientSndRoomtype = -1;

	UpdateKeyCatchers ();

	// reset all ammo values to 0
	for ( int i = 0; i < MAX_AMMO_SLOTS; i++ )
	{
		m_rgAmmo[i] = 0;
		m_rgAmmoLast[i] = 0;  // client ammo values also have to be reset  (the death hud clear messages does on the client side)
	}

	m_lastx = m_lasty = 0;
	
	m_flNextChatTime = gpGlobals->time;

	g_pGameRules->PlayerSpawn( this );

	// create a cinematic collision box
	m_pUserData = WorldPhysic->CreateBoxFromEntity( this );
}

void CBasePlayer :: CheckCompatibility( void )
{
	hudtextparms_t	m_textParms;

	m_textParms.channel = 0;
	m_textParms.x = -1;
	m_textParms.y = -1;
	m_textParms.effect = 0;

	m_textParms.r1 = 255;
	m_textParms.g1 = 255;
	m_textParms.b1 = 255;
	m_textParms.a1 = 200;

	m_textParms.r2 = 255;
	m_textParms.g2 = 160;
	m_textParms.b2 = 0;
	m_textParms.a2 = 200;
	m_textParms.fadeinTime = 3;
	m_textParms.fadeoutTime = 3;
	m_textParms.holdTime = 10;
	m_textParms.fxTime = 0.25;

	if( !g_fPhysicInitialized )
	{
		UTIL_HudMessage( this, m_textParms, "You use is too old version of Xash3D engine.\nVisit www.hlfx.ru/forum for updates." );
	}
}

void CBasePlayer :: Precache( void )
{
	for( const char *kind : { "slosh", "snow" } )
	{
		for( int i = 1; i <= 4; i++ )
		{
			const std::string name = std::string( "player/pl_" ) + kind + std::to_string( i ) + ".wav";
			const std::string ogg = "sound/player/pl_" + std::string( kind ) + std::to_string( i ) + ".ogg";
			if( fs::FileExists(( "sound/" + name ).c_str( )) || fs::FileExists( ogg.c_str( )))
				UTIL_PrecacheSound( name.c_str( ));
		}
	}
	// in the event that the player JUST spawned, and the level node graph
	// was loaded, fix all of the node graph pointers before the game starts.
	
	// !!!BUGBUG - now that we have multiplayer, this needs to be moved!
	if ( WorldGraph.m_fGraphPresent && !WorldGraph.m_fGraphPointersSet )
	{
		if ( !WorldGraph.FSetGraphPointers() )
		{
			ALERT ( at_console, "**Graph pointers were not set!\n");
		}
		else
		{
			ALERT ( at_console, "**Graph Pointers Set!\n" );
		} 
	}

	// SOUNDS / MODELS ARE PRECACHED in ClientPrecache() (game specific)
	// because they need to precache before any clients have connected

	// init geiger counter vars during spawn and each time
	// we cross a level transition

	m_flgeigerRange = 1000;
	m_igeigerRangePrev = 1000;

	memset( m_iClientWeapons, -1, MAX_WEAPON_BYTES );

	// m_bitsDamageType is kept: this also runs after a restore, poison has to continue then
	m_bitsHUDDamage = -1;
	m_nCustomSprayFrames = -1;	// the client sends its logo again

	m_iClientBattery = -1;
	m_iClientSndRoomtype = -1;
	m_flFlashLightTime = 1;

	m_bRainNeedsUpdate = 1;

	m_iTrain |= TRAIN_NEW;

	LinkUserMessages();

	m_iStartMessage = 1;// send player init messages
	m_iUpdateTime = 5;  // won't update for 1/2 a second

	if ( gInitHUD )
		m_fInitHUD = TRUE;
}

//
// Marks everything as new so the player will resend this to the hud.
//
void CBasePlayer::RenewItems(void)
{

}

bool CBasePlayer::CanEnterVehicle( CBaseEntity *pVehicle )
{
	// Must be alive
	if ( IsAlive() == false )
		return false;

	// Can't be pulled by a barnacle
	if ( FBitSet( m_afPhysicsFlags, PFLAG_ONBARNACLE|PFLAG_ONROPE ))
		return false;

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Entering this player into a vehicle
//-----------------------------------------------------------------------------
bool CBasePlayer::EnterVehicle( CBaseEntity *pVehicle )
{
	if( !CanEnterVehicle( pVehicle ))
		return false;

	SET_VIEW( edict(), pVehicle->edict() );
	MakeNonSolid();
	RelinkEntity();
	g_engfuncs.pfnSetPhysicsKeyValue( edict(), "incar", "1" );
	m_iInCarState = VEHICLE_ENTERING;
	pev->movetype = MOVETYPE_NONE;
	SetLocalAngles( pVehicle->GetAbsAngles() );
	SetLocalOrigin( pVehicle->GetAbsOrigin() );
	SetParent( pVehicle );

	if( m_pActiveItem )
	{
		m_pActiveItem->Holster();
		pev->weaponmodel = 0;
	}

	m_iHideHUD |= HIDEHUD_WEAPONS;
	m_pVehicle = pVehicle;

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Remove this player from a vehicle
//-----------------------------------------------------------------------------
void CBasePlayer::LeaveVehicle( const Vector &vecExitPoint, const Vector &vecExitAngles )
{
	SetParent( 0 );

	g_engfuncs.pfnSetPhysicsKeyValue( edict(), "incar", "0" );
	m_iInCarState = VEHICLE_INACTIVE;

	SetAbsOrigin( vecExitPoint );
	SetAbsAngles( vecExitAngles );
	// Clear out any leftover velocity
	SetAbsVelocity( g_vecZero );

	Vector qAngles = vecExitAngles;
	qAngles[ROLL] = 0;
	SnapEyeAngles( qAngles );

	m_iHideHUD &= ~HIDEHUD_WEAPONS;
	m_pVehicle = NULL;

	RestoreSolid();
	RelinkEntity();
	pev->movetype = MOVETYPE_WALK;

	SET_VIEW( edict(), edict() );
}

void CBasePlayer::UpdateHoldableItem( void )
{
	// max distance from eye before drag cancels (initial distance + this offset)
	constexpr float cancelDistOffset = 64.0f;

	if (m_pHoldableItem == NULL )
		return;

	UTIL_MakeVectors ( pev->v_angle );

	Vector vecSrc = EyePosition ();
	Vector vecDst = vecSrc + gpGlobals->v_forward * m_flHoldableItemDistance;

	if( m_pHoldableItem->m_iActorType == ACTOR_DYNAMIC )
	{
		Vector vecItemPos = m_pHoldableItem->GetAbsOrigin();

		// cancel dragging if item is too far from player (e.g. stuck on geometry)
		Vector vecToItem = vecItemPos - vecSrc;
		float flDist = vecToItem.Length();
		if( flDist > m_flHoldableItemDistance + cancelDistOffset )
		{
			DropHoldableItem();
			return;
		}

		// build target quaternion from camera + stored relative rotation
		matrix3x3 camMat(Vector(0.f, pev->v_angle.y, 0.f));
		Vector4D camQuat, targetQuat;
		camMat.GetQuaternion( camQuat );
		QuaternionMultiply( camQuat, m_quatHoldableRelative, targetQuat );

		WorldPhysic->SetHoldableTarget( m_pHoldableItem, vecDst, targetQuat );

		// refresh the last valid position
		m_vecHoldableItemPosition = vecItemPos;
	}
	else // old kinematic approach for non-dynamic items
	{
		TraceResult tr;
		TRACE_MONSTER_HULL(m_pHoldableItem->edict(), vecSrc, vecDst, dont_ignore_monsters, m_pHoldableItem->edict(), &tr);

		Vector newOrigin = tr.vecEndPos;
		UTIL_SetOrigin(m_pHoldableItem, newOrigin);

		// make sure what new position is valid
		TRACE_MONSTER_HULL(m_pHoldableItem->edict(), newOrigin, newOrigin, dont_ignore_monsters, m_pHoldableItem->edict(), &tr);

		if (tr.fStartSolid || tr.fAllSolid)
		{
			// this is bad place. Restore old valid origin
			UTIL_SetOrigin(m_pHoldableItem, m_vecHoldableItemPosition);
			return;
		}

		Vector vecAngles = m_pHoldableItem->GetLocalAngles();

		// NOTE: we not afraid gimball lock here because only YAW rotation is used
		vecAngles.y = m_pHoldableItem->pev->fuser2 + pev->v_angle.y;
		m_pHoldableItem->SetLocalAngles(vecAngles);

		// refresh the last valid position
		m_vecHoldableItemPosition = m_pHoldableItem->GetAbsOrigin();
	}
}

void CBasePlayer::PickHoldableItem( CBaseEntity *pObject )
{
	if (pObject->m_fPicked || pObject->m_hParent != NULL)
	{
		// item is already picked by another player, play use sound and return
		EmitSoundScript( "Player.Use" );
		return;
	}

	// member distance and the last valid origin
	constexpr float minimalDistance = 56.0f;
	m_vecHoldableItemPosition = pObject->GetAbsOrigin();
	m_flHoldableItemDistance = std::max((m_vecHoldableItemPosition - EyePosition()).Length(), minimalDistance);

	pObject->ClearGroundEntity ();
	m_pHoldableItem = pObject;
	pObject->m_fPicked = TRUE;

	if( m_pHoldableItem->m_iActorType == ACTOR_DYNAMIC )
	{
		// keep as dynamic rigid body, zero velocity to prevent momentum
		WorldPhysic->SetVelocity( m_pHoldableItem, g_vecZero );
		WorldPhysic->SetAvelocity( m_pHoldableItem, g_vecZero );
		pObject->SetAbsVelocity( g_vecZero );
		pObject->SetLocalAvelocity( g_vecZero );

		// store full camera→object relative rotation as quaternion
		matrix3x3 camMat(Vector(0.f, pev->v_angle.y, 0.f));
		matrix4x4 objTransform;
		WorldPhysic->GetTransform( pObject, objTransform );
		matrix3x3 objMat;
		objMat = objTransform;

		Vector4D camQuat, objQuat, conjCam;
		camMat.GetQuaternion( camQuat );
		objMat.GetQuaternion( objQuat );
		QuaternionConjugate( camQuat, conjCam );
		QuaternionMultiply( conjCam, objQuat, m_quatHoldableRelative );
	}
	else
	{
		pObject->MakeNonMoving ();
		WorldPhysic->MakeKinematic( m_pHoldableItem, TRUE );
		pObject->pev->fuser2 = pObject->GetLocalAngles().y - pev->v_angle.y;
	}
}

void CBasePlayer::DropHoldableItem( void )
{
	CBaseEntity *pObject = m_pHoldableItem;

	m_pHoldableItem = NULL;

	pObject->RestoreMoveType();
	pObject->ClearGroundEntity ();
	pObject->m_fPicked = FALSE;
	pObject->SetAbsVelocity( GetAbsVelocity() );
	pObject->SetBaseVelocity( GetBaseVelocity() );	// in case player is standing on the conveyor belt

	if( pObject->m_iActorType == ACTOR_DYNAMIC )
	{
		WorldPhysic->ClearHoldableTarget( pObject );
		WorldPhysic->MakeKinematic( pObject, FALSE );
		WorldPhysic->AddForce( pObject, GetAbsVelocity() * 3000.0f );
	}
}

int CBasePlayer::Restore( CRestore &restore )
{
	int status = BaseClass::Restore(restore);
	if ( !status )
		return 0;

	SAVERESTOREDATA *pSaveData = (SAVERESTOREDATA *)gpGlobals->pSaveData;

	// landmark isn't present.
	if( !pSaveData->fUseLandmark )
	{
		ALERT( at_console, "No Landmark:%s\n", pSaveData->szLandmarkName );

		// default to normal spawn
		edict_t *pentSpawnSpot = EntSelectSpawnPoint( this );
		CBaseEntity *pSpawnSpot = CBaseEntity::Instance( pentSpawnSpot );
		SetAbsOrigin( pSpawnSpot->GetAbsOrigin() + Vector( 0, 0, 1 ));
		SetAbsAngles( pSpawnSpot->GetAbsAngles( ));
	}

	pev->v_angle.z = 0;		// Clear out roll

	SetAbsAngles( pev->v_angle );
	pev->fixangle = TRUE;	// turn this way immediately

	// Copied from spawn() for now
	m_bloodColor = BLOOD_COLOR_RED;

	g_ulModelIndexPlayer = pev->modelindex;

	if ( FBitSet(pev->flags, FL_DUCKING) ) 
	{
		UTIL_SetSize(pev, VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX);
	}
	else
	{
		UTIL_SetSize(pev, VEC_HULL_MIN, VEC_HULL_MAX);
	}

	g_engfuncs.pfnSetPhysicsKeyValue( edict(), "hl", "1" );

	if ( m_fLongJump )
	{
		g_engfuncs.pfnSetPhysicsKeyValue( edict(), "slj", "1" );
	}
	else
	{
		g_engfuncs.pfnSetPhysicsKeyValue( edict(), "slj", "0" );
	}

	g_engfuncs.pfnSetPhysicsKeyValue( edict(), "incar", va( "%d", m_iInCarState ));
	SetSuppressed( m_iSuppressed );
	if( FBitSet( pev->effects, EF_DIMLIGHT ))
		m_bFlashlightOn = true;	// saved before the member existed

	RenewItems();

	// HACK:	This variable is saved/restored in CBaseMonster as a time variable, but we're using it
	//			as just a counter.  Ideally, this needs its own variable that's saved as a plain float.
	//			Barring that, we clear it out here instead of using the incorrect restored time value.
	m_flNextAttack = 0.0f;

	return status;
}


const char *CBasePlayer::TeamID( void )
{
	if ( pev == NULL )		// Not fully connected yet
		return "";

	// return their team name
	return m_szTeamName;
}


BOOL CBasePlayer :: FlashlightIsOn( void )
{
	return m_bFlashlightOn;	// a flickering light has no EF_DIMLIGHT at times
}


void CBasePlayer :: FlashlightTurnOn( void )
{
	if ( !g_pGameRules->FAllowFlashlight() )
	{
		return;
	}

	// without a lamp the night vision takes its place, it uses the same battery
	if( HasFlashlight( ) || m_bNightVision )
	{
		m_bFlashlightOn = true;
		m_bNightVisionOn = !HasFlashlight();
		EmitSoundScript( m_bNightVisionOn ? "Player.NVGOn" : "Player.FlashlightOn" );
		if( m_bNightVisionOn )
			SendNightVision();
		else SetBits(pev->effects, EF_DIMLIGHT);
		MESSAGE_BEGIN( MSG_ONE, gmsgFlashlight, NULL, pev );
		WRITE_BYTE(1);
		WRITE_BYTE(m_iFlashBattery);
		MESSAGE_END();

		m_flFlashLightTime = FLASH_DRAIN_TIME + gpGlobals->time;

	}
}


void CBasePlayer :: SendNightVision( void )
{
	MESSAGE_BEGIN( MSG_ONE, gmsgNightVision, NULL, pev );
		WRITE_BYTE( m_bNightVisionOn );
	MESSAGE_END();
}


void CBasePlayer :: FlashlightTurnOff( void )
{
	EmitSoundScript( m_bNightVisionOn ? "Player.NVGOff" : "Player.FlashlightOff" );
	m_bFlashlightOn = false;
	if( m_bNightVisionOn )
	{
		m_bNightVisionOn = false;
		SendNightVision();
	}
	ClearBits(pev->effects, EF_DIMLIGHT);
	MESSAGE_BEGIN( MSG_ONE, gmsgFlashlight, NULL, pev );
	WRITE_BYTE(0);
	WRITE_BYTE(m_iFlashBattery);
	MESSAGE_END();

	m_flFlashLightTime = FLASH_CHARGE_TIME + gpGlobals->time;

}

/*
============
ImpulseCommands
============
*/
extern float g_flWeaponCheat;


/*
============
ItemPostFrame

Called every frame by the player PostThink
============
*/
void CBasePlayer::LeaveXen( void )
{
	if( !m_fInXen )
		return;
	m_fInXen = FALSE;
	pev->gravity = 1.0f;
	m_iSndRoomtype = m_iDisplacerRoomtype;
}

//=========================================================
// FBecomeProne - Overridden for the player to set the proper
// physics flags when a barnacle grabs player.
//=========================================================
BOOL CBasePlayer :: FBecomeProne ( void )
{
	m_afPhysicsFlags |= PFLAG_ONBARNACLE;
	return TRUE;
}

//=========================================================
// BarnacleVictimBitten - bad name for a function that is called
// by Barnacle victims when the barnacle pulls their head
// into its mouth. For the player, just die.
//=========================================================
void CBasePlayer :: BarnacleVictimBitten ( entvars_t *pevBarnacle )
{
	TakeDamage ( pevBarnacle, pevBarnacle, pev->health + pev->armorvalue, DMG_SLASH | DMG_ALWAYSGIB );
}

//=========================================================
// BarnacleVictimReleased - overridden for player who has
// physics flags concerns. 
//=========================================================
void CBasePlayer :: BarnacleVictimReleased ( void )
{
	m_afPhysicsFlags &= ~PFLAG_ONBARNACLE;
}


//=========================================================
// Illumination 
// return player light level plus virtual muzzle flash
//=========================================================
int CBasePlayer :: Illumination( void )
{
	int iIllum = CBaseEntity::Illumination( );

	iIllum += m_iWeaponFlash;
	if (iIllum > 255)
		return 255;
	return iIllum;
}


void CBasePlayer :: EnableControl(BOOL fControl)
{
	if (!fControl)
	{
		pev->flags |= FL_FROZEN;
		SetAbsVelocity( g_vecZero );
	}
	else
		pev->flags &= ~FL_FROZEN;

}

void CBasePlayer :: HideWeapons( BOOL fHideWeapons )
{
	if( fHideWeapons )
	{
		if( m_pActiveItem )
		{
			m_pActiveItem->Holster();
			pev->weaponmodel = 0;
			// viewmodel reset in tank
		}

		m_iHideHUD |= HIDEHUD_WEAPONS;
	}
	else
	{
		// bring back player's weapons
		if( m_pActiveItem )
			m_pActiveItem->Deploy();

		m_iHideHUD &= ~HIDEHUD_WEAPONS;
	}
}

#define DOT_1DEGREE   0.9998476951564
#define DOT_2DEGREE   0.9993908270191
#define DOT_3DEGREE   0.9986295347546
#define DOT_4DEGREE   0.9975640502598
#define DOT_5DEGREE   0.9961946980917
#define DOT_6DEGREE   0.9945218953683
#define DOT_7DEGREE   0.9925461516413
#define DOT_8DEGREE   0.9902680687416
#define DOT_9DEGREE   0.9876883405951
#define DOT_10DEGREE  0.9848077530122
#define DOT_15DEGREE  0.9659258262891
#define DOT_20DEGREE  0.9396926207859
#define DOT_25DEGREE  0.9063077870367

Vector CBasePlayer :: AutoaimDeflection( Vector &vecSrc, float flDist, float flDelta  )
{
	edict_t		*pEdict = INDEXENT( 1 );
	CBaseEntity	*pEntity;
	float		bestdot;
	Vector		bestdir;
	edict_t		*bestent;
	TraceResult tr;

	if ( g_psv_aim->value == 0 )
	{
		ResetAutoaim ();
		return g_vecZero;
	}

	UTIL_MakeVectors( pev->v_angle + pev->punchangle + m_vecAutoAim );

	// try all possible entities
	bestdir = gpGlobals->v_forward;
	bestdot = flDelta; // +- 10 degrees
	bestent = NULL;

	m_fOnTarget = FALSE;

	UTIL_TraceLine( vecSrc, vecSrc + bestdir * flDist, dont_ignore_monsters, edict(), &tr );


	if ( tr.pHit && tr.pHit->v.takedamage != DAMAGE_NO)
	{
		// don't look through water
		if (!((pev->waterlevel != 3 && tr.pHit->v.waterlevel == 3) 
			|| (pev->waterlevel == 3 && tr.pHit->v.waterlevel == 0)))
		{
			if (tr.pHit->v.takedamage == DAMAGE_AIM)
				m_fOnTarget = TRUE;

			return m_vecAutoAim;
		}
	}

	for ( int i = 1; i < gpGlobals->maxEntities; i++, pEdict++ )
	{
		Vector center;
		Vector dir;
		float dot;

		if ( pEdict->free )	// Not in use
			continue;
		
		if (pEdict->v.takedamage != DAMAGE_AIM)
			continue;
		if (pEdict == edict())
			continue;
//		if (pev->team > 0 && pEdict->v.team == pev->team)
//			continue;	// don't aim at teammate
		if ( !g_pGameRules->ShouldAutoAim( this, pEdict ) )
			continue;

		pEntity = Instance( pEdict );
		if (pEntity == NULL)
			continue;

		if (!pEntity->IsAlive())
			continue;

		// don't look through water
		if ((pev->waterlevel != 3 && pEntity->pev->waterlevel == 3) 
			|| (pev->waterlevel == 3 && pEntity->pev->waterlevel == 0))
			continue;

		center = pEntity->BodyTarget( vecSrc );

		dir = (center - vecSrc).Normalize( );

		// make sure it's in front of the player
		if (DotProduct (dir, gpGlobals->v_forward ) < 0)
			continue;

		dot = fabs( DotProduct (dir, gpGlobals->v_right ) ) 
			+ fabs( DotProduct (dir, gpGlobals->v_up ) ) * 0.5;

		// tweek for distance
		dot *= 1.0 + 0.2 * ((center - vecSrc).Length() / flDist);

		if (dot > bestdot)
			continue;	// to far to turn

		UTIL_TraceLine( vecSrc, center, dont_ignore_monsters, edict(), &tr );
		if (tr.flFraction != 1.0 && tr.pHit != pEdict)
		{
			// ALERT( at_console, "hit %s, can't see %s\n", STRING( tr.pHit->v.classname ), STRING( pEdict->v.classname ) );
			continue;
		}

		// don't shoot at friends
		if (IRelationship( pEntity ) < 0)
		{
			if ( !pEntity->IsPlayer() && !g_pGameRules->IsDeathmatch())
				// ALERT( at_console, "friend\n");
				continue;
		}

		// can shoot at this one
		bestdot = dot;
		bestent = pEdict;
		bestdir = dir;
	}

	if (bestent)
	{
		bestdir = UTIL_VecToAngles (bestdir);
		bestdir = bestdir - pev->v_angle - pev->punchangle;

		if (bestent->v.takedamage == DAMAGE_AIM)
			m_fOnTarget = TRUE;

		return bestdir;
	}

	return Vector( 0, 0, 0 );
}


void CBasePlayer :: ResetAutoaim( void )
{
	if( m_vecAutoAim.x != 0 || m_vecAutoAim.y != 0 )
	{
		SET_CROSSHAIRANGLE( edict(), 0, 0 );
		m_vecAutoAim = g_vecZero;
		m_lastx = m_lastx = 0;
	}

	m_fOnTarget = FALSE;
}

CRope *CBasePlayer :: GetRope( void )
{
	return (CRope *)(CBaseEntity *)m_hRope;
}

void CBasePlayer :: SetRope( CRope *pRope )
{
	m_hRope = (CBaseEntity *)pRope;
}

/*
=============
SetCustomDecalFrames

  UNDONE:  Determine real frame limit, 8 is a placeholder.
  Note:  -1 means no custom frames present.
=============
*/
void CBasePlayer :: SetCustomDecalFrames( int nFrames )
{
	if (nFrames > 0 &&
		nFrames < 8)
		m_nCustomSprayFrames = nFrames;
	else
		m_nCustomSprayFrames = -1;
}

/*
=============
GetCustomDecalFrames

  Returns the # of custom frames this player's custom clan logo contains.
=============
*/
int CBasePlayer :: GetCustomDecalFrames( void )
{
	return m_nCustomSprayFrames;
}

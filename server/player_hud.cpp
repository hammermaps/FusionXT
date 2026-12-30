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

player_hud.cpp - what the server sends to the HUD and the suit voice, split from player.cpp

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


//Player ID
void CBasePlayer::InitStatusBar()
{
	m_flStatusBarDisappearDelay = 0;
	m_SbarString1[0] = m_SbarString0[0] = 0; 
}

void CBasePlayer::UpdateStatusBar()
{
	int newSBarState[ SBAR_END ];
	char sbuf0[ SBAR_STRING_SIZE ];
	char sbuf1[ SBAR_STRING_SIZE ];

	memset( newSBarState, 0, sizeof(newSBarState) );
	Str_Copy( sbuf0, m_SbarString0 );
	Str_Copy( sbuf1, m_SbarString1 );

	// Find an ID Target
	TraceResult tr;
	UTIL_MakeVectors( pev->v_angle + pev->punchangle );
	Vector vecSrc = EyePosition();
	Vector vecEnd = vecSrc + (gpGlobals->v_forward * MAX_ID_RANGE);
	UTIL_TraceLine( vecSrc, vecEnd, dont_ignore_monsters, edict(), &tr);

	if (tr.flFraction != 1.0)
	{
		if ( !FNullEnt( tr.pHit ) )
		{
			CBaseEntity *pEntity = CBaseEntity::Instance( tr.pHit );

			if (pEntity && pEntity->Classify() == CLASS_PLAYER)
			{
				newSBarState[ SBAR_ID_TARGETNAME ] = ENTINDEX( pEntity->edict() );
				Str_Copy( sbuf1, "1 %p1\n2 Health: %i2%%\n3 Armor: %i3%%" );

				// allies and medics get to see the targets health
				if ( g_pGameRules->PlayerRelationship( this, pEntity ) == GR_TEAMMATE )
				{
					newSBarState[ SBAR_ID_TARGETHEALTH ] = 100 * (pEntity->pev->health / pEntity->pev->max_health);
					newSBarState[ SBAR_ID_TARGETARMOR ] = pEntity->pev->armorvalue; //No need to get it % based since 100 it's the max.
				}

				m_flStatusBarDisappearDelay = gpGlobals->time + 1.0;
			}
		}
		else if ( m_flStatusBarDisappearDelay > gpGlobals->time )
		{
			// hold the values for a short amount of time after viewing the object
			newSBarState[ SBAR_ID_TARGETNAME ] = m_izSBarState[ SBAR_ID_TARGETNAME ];
			newSBarState[ SBAR_ID_TARGETHEALTH ] = m_izSBarState[ SBAR_ID_TARGETHEALTH ];
			newSBarState[ SBAR_ID_TARGETARMOR ] = m_izSBarState[ SBAR_ID_TARGETARMOR ];
		}
	}

	BOOL bForceResend = FALSE;

	if ( strcmp( sbuf0, m_SbarString0 ) )
	{
		MESSAGE_BEGIN( MSG_ONE, gmsgStatusText, NULL, pev );
			WRITE_BYTE( 0 );
			WRITE_STRING( sbuf0 );
		MESSAGE_END();

		Str_Copy( m_SbarString0, sbuf0 );

		// make sure everything's resent
		bForceResend = TRUE;
	}

	if ( strcmp( sbuf1, m_SbarString1 ) )
	{
		MESSAGE_BEGIN( MSG_ONE, gmsgStatusText, NULL, pev );
			WRITE_BYTE( 1 );
			WRITE_STRING( sbuf1 );
		MESSAGE_END();

		Str_Copy( m_SbarString1, sbuf1 );

		// make sure everything's resent
		bForceResend = TRUE;
	}

	// Check values and send if they don't match
	for (int i = 1; i < SBAR_END; i++)
	{
		if ( newSBarState[i] != m_izSBarState[i] || bForceResend )
		{
			MESSAGE_BEGIN( MSG_ONE, gmsgStatusValue, NULL, pev );
				WRITE_BYTE( i );
				WRITE_SHORT( newSBarState[i] );
			MESSAGE_END();

			m_izSBarState[i] = newSBarState[i];
		}
	}
}

/*
THE POWER SUIT

The Suit provides 3 main functions: Protection, Notification and Augmentation. 
Some functions are automatic, some require power. 
The player gets the suit shortly after getting off the train in C1A0 and it stays
with him for the entire game.

Protection

	Heat/Cold
		When the player enters a hot/cold area, the heating/cooling indicator on the suit 
		will come on and the battery will drain while the player stays in the area. 
		After the battery is dead, the player starts to take damage. 
		This feature is built into the suit and is automatically engaged.
	Radiation Syringe
		This will cause the player to be immune from the effects of radiation for N seconds. Single use item.
	Anti-Toxin Syringe
		This will cure the player from being poisoned. Single use item.
	Health
		Small (1st aid kits, food, etc.)
		Large (boxes on walls)
	Armor
		The armor works using energy to create a protective field that deflects a
		percentage of damage projectile and explosive attacks. After the armor has been deployed,
		it will attempt to recharge itself to full capacity with the energy reserves from the battery.
		It takes the armor N seconds to fully charge. 

Notification (via the HUD)

x	Health
x	Ammo  
x	Automatic Health Care
		Notifies the player when automatic healing has been engaged. 
x	Geiger counter
		Classic Geiger counter sound and status bar at top of HUD 
		alerts player to dangerous levels of radiation. This is not visible when radiation levels are normal.
x	Poison
	Armor
		Displays the current level of armor. 

Augmentation 

	Reanimation (w/adrenaline)
		Causes the player to come back to life after he has been dead for 3 seconds. 
		Will not work if player was gibbed. Single use.
	Long Jump
		Used by hitting the ??? key(s). Caused the player to further than normal.
	SCUBA	
		Used automatically after picked up and after player enters the water. 
		Works for N seconds. Single use.	
	
Things powered by the battery

	Armor		
		Uses N watts for every M units of damage.
	Heat/Cool	
		Uses N watts for every second in hot/cold area.
	Long Jump	
		Uses N watts for every jump.
	Alien Cloak	
		Uses N watts for each use. Each use lasts M seconds.
	Alien Shield	
		Augments armor. Reduces Armor drain by one half
 
*/

// if in range of radiation source, ping geiger counter

#define GEIGERDELAY 0.25

void CBasePlayer :: UpdateGeigerCounter( void )
{
	BYTE range;

	// delay per update ie: don't flood net with these msgs
	if (gpGlobals->time < m_flgeigerDelay)
		return;

	m_flgeigerDelay = gpGlobals->time + GEIGERDELAY;
		
	// send range to radition source to client

	range = (BYTE) (m_flgeigerRange / 4);

	if (range != m_igeigerRangePrev)
	{
		m_igeigerRangePrev = range;

		MESSAGE_BEGIN( MSG_ONE, gmsgGeigerRange, NULL, pev );
			WRITE_BYTE( range );
		MESSAGE_END();
	}

	// reset counter and semaphore
	if (!RANDOM_LONG(0,3))
		m_flgeigerRange = 1000;

}

/*
================
CheckSuitUpdate

Play suit update if it's time
================
*/

#define SUITUPDATETIME	3.5
#define SUITFIRSTUPDATETIME 0.1

void CBasePlayer::CheckSuitUpdate()
{
	int i;
	int isentence = 0;
	int isearch = m_iSuitPlayNext;
	
	// Ignore suit updates if no suit
	if ( !HasWeapon( WEAPON_SUIT ))
		return;

	// if in range of radiation source, ping geiger counter
	UpdateGeigerCounter();

	if ( g_pGameRules->IsMultiplayer() )
	{
		// don't bother updating HEV voice in multiplayer.
		return;
	}

	if ( gpGlobals->time >= m_flSuitUpdate && m_flSuitUpdate > 0)
	{
		// play a sentence off of the end of the queue
		for (i = 0; i < CSUITPLAYLIST; i++)
			{
			if ( (isentence = m_rgSuitPlayList[isearch] ))
				break;
			
			if (++isearch == CSUITPLAYLIST)
				isearch = 0;
			}

		if (isentence)
		{
			m_rgSuitPlayList[isearch] = 0;
			if (isentence > 0)
			{
				// play sentence number

				char sentence[64];
				Q_snprintf( sentence, sizeof( sentence ), "!%s", SENTENCEG_Name( isentence ));
				EMIT_SOUND_SUIT(ENT(pev), sentence);
			}
			else
			{
				// play sentence group
				EMIT_GROUPID_SUIT(ENT(pev), -isentence);
			}
		m_flSuitUpdate = gpGlobals->time + SUITUPDATETIME;
		}
		else
			// queue is empty, don't check 
			m_flSuitUpdate = 0;
	}
}
 
// add sentence to suit playlist queue. if fgroup is true, then
// name is a sentence group (HEV_AA), otherwise name is a specific
// sentence name ie: !HEV_AA0.  If iNoRepeat is specified in
// seconds, then we won't repeat playback of this word or sentence
// for at least that number of seconds.

void CBasePlayer::SetSuitUpdate(char *name, int fgroup, int iNoRepeatTime)
{
	if( m_pPickup && name && !fgroup && !m_pPickup->suitSentence.empty( ))
	{
		name = (char *)m_pPickup->suitSentence.c_str();
		if( m_pPickup->suitSentenceInterval >= 0.0f )
			iNoRepeatTime = (int)m_pPickup->suitSentenceInterval;
		m_bPickupSpoke = true;
	}

	int i;
	int isentence;
	int iempty = -1;
	
	// Ignore suit updates if no suit
	if ( !HasWeapon( WEAPON_SUIT ))
		return;

	// clearing the queue (no name) is always possible
	const player_template_t *playerTemplate = PlayerTemplate( this );
	if( name && !( playerTemplate && playerTemplate->suitSentences ? *playerTemplate->suitSentences : g_features.suit_sentences ))
		return;

	if ( g_pGameRules->IsMultiplayer() )
	{
		// due to static channel design, etc. We don't play HEV sounds in multiplayer right now.
		return;
	}

	// if name == NULL, then clear out the queue

	if (!name)
	{
		for (i = 0; i < CSUITPLAYLIST; i++)
			m_rgSuitPlayList[i] = 0;
		return;
	}
	// get sentence or group number
	if (!fgroup)
	{
		isentence = SENTENCEG_Lookup(name, NULL);
		if (isentence < 0)
			return;
	}
	else
		// mark group number as negative
		isentence = -SENTENCEG_GetIndex(name);

	// check norepeat list - this list lets us cancel
	// the playback of words or sentences that have already
	// been played within a certain time.

	for (i = 0; i < CSUITNOREPEAT; i++)
	{
		if (isentence == m_rgiSuitNoRepeat[i])
			{
			// this sentence or group is already in 
			// the norepeat list

			if (m_rgflSuitNoRepeatTime[i] < gpGlobals->time)
				{
				// norepeat time has expired, clear it out
				m_rgiSuitNoRepeat[i] = 0;
				m_rgflSuitNoRepeatTime[i] = 0.0;
				iempty = i;
				break;
				}
			else
				{
				// don't play, still marked as norepeat
				return;
				}
			}
		// keep track of empty slot
		if (!m_rgiSuitNoRepeat[i])
			iempty = i;
	}

	// sentence is not in norepeat list, save if norepeat time was given

	if (iNoRepeatTime)
	{
		if (iempty < 0)
			iempty = RANDOM_LONG(0, CSUITNOREPEAT-1); // pick random slot to take over
		m_rgiSuitNoRepeat[iempty] = isentence;
		m_rgflSuitNoRepeatTime[iempty] = iNoRepeatTime + gpGlobals->time;
	}

	// find empty spot in queue, or overwrite last spot
	
	m_rgSuitPlayList[m_iSuitPlayNext++] = isentence;
	if (m_iSuitPlayNext == CSUITPLAYLIST)
		m_iSuitPlayNext = 0;

	if (m_flSuitUpdate <= gpGlobals->time)
	{
		if (m_flSuitUpdate == 0)
			// play queue is empty, don't delay too long before playback
			m_flSuitUpdate = gpGlobals->time + SUITFIRSTUPDATETIME;
		else 
			m_flSuitUpdate = gpGlobals->time + SUITUPDATETIME; 
	}

}

/*
===============
ForceClientDllUpdate

When recording a demo, we need to have the server tell us the entire client state
so that the client side .dll can behave correctly.
Reset stuff so that the state is transmitted.
===============
*/
void CBasePlayer :: ForceClientDllUpdate( void )
{
	m_iClientHealth  = -1;
	m_iClientBattery = -1;
	m_iClientSndRoomtype = -1;
	memset( m_iClientWeapons, -1, MAX_WEAPON_BYTES );
	m_iStartMessage = 1; // send player init messages
	m_iTrain |= TRAIN_NEW;  // Force new train message.
	m_fWeapon = FALSE;          // Force weapon send
	m_fKnownItem = FALSE;    // Force weaponinit messages.
	memset( m_rgAmmoLast, 0, sizeof( m_rgAmmoLast ));	// and those of the ammo
	m_bRainNeedsUpdate = true;
	m_fInitHUD = TRUE;		// Force HUD gmsgResetHUD message

	// Now force all the necessary messages
	//  to be sent.
	UpdateClientData();
}

/*
=========================================================
	UpdateClientData

resends any changed player HUD info to the client.
Called every frame by PlayerPreThink
Also called at start of demo recording and playback by
ForceClientDllUpdate to ensure the demo gets messages
reflecting all of the HUD state info.
=========================================================
*/
void CBasePlayer :: UpdateClientData( void )
{
	if (m_fInitHUD)
	{
		m_fInitHUD = FALSE;
		GameFeatures_ReportErrors( pev );
		gInitHUD = FALSE;

		MESSAGE_BEGIN( MSG_ONE, gmsgResetHUD, NULL, pev );
			WRITE_BYTE( 0 );
		MESSAGE_END();
		ResendNotes();	// the client has forgotten them

		if ( !m_fGameHUDInitialized )
		{
			MESSAGE_BEGIN( MSG_ONE, gmsgInitHUD, NULL, pev );
			MESSAGE_END();

			g_pGameRules->InitHUD( this );
			m_fGameHUDInitialized = TRUE;
			if ( g_pGameRules->IsMultiplayer() )
			{
				UTIL_FireTargets( "game_playerjoin", this, this, USE_TOGGLE, 0 );
			}

			CheckCompatibility();
			m_iStartMessage = 1; //send player init messages
		}

		UTIL_FireTargets( "game_playerspawn", this, this, USE_TOGGLE, 0 );

		InitStatusBar();

		for( int i = 1; i < gpGlobals->maxEntities; i++ )
		{
			edict_t *pEdict = INDEXENT( i );
			CBaseEntity *pEntity = ( pEdict && !pEdict->free ) ? CBaseEntity::Instance( pEdict ) : NULL;
			if( pEntity )
				pEntity->SendInitialState( this );
		}
		SendNightVision();
		SendHudColors();
	}

	if ( m_iHideHUD != m_iClientHideHUD )
	{
		MESSAGE_BEGIN( MSG_ONE, gmsgHideWeapon, NULL, pev );
			WRITE_BYTE( m_iHideHUD );
		MESSAGE_END();

		m_iClientHideHUD = m_iHideHUD;
	}

	if ( memcmp( m_iWeapons, m_iClientWeapons, MAX_WEAPON_BYTES ))
	{
		MESSAGE_BEGIN( MSG_ONE, gmsgWeapons, NULL, pev );
			WRITE_BYTES( m_iWeapons, MAX_WEAPON_BYTES );
		MESSAGE_END();

		memcpy( m_iClientWeapons, m_iWeapons, MAX_WEAPON_BYTES );
	}

	if ( m_iFOV != m_iClientFOV )
	{
		MESSAGE_BEGIN( MSG_ONE, gmsgSetFOV, NULL, pev );
			WRITE_BYTE( m_iFOV );
		MESSAGE_END();

		// cache FOV change at end of function, so weapon updates can see that FOV has changed
	}

          if( m_iSndRoomtype != m_iClientSndRoomtype )
          {
		//update dsp sound
          	MESSAGE_BEGIN( MSG_ONE, SVC_ROOMTYPE, NULL, pev );
			WRITE_SHORT( m_iSndRoomtype );
		MESSAGE_END();
          	m_iClientSndRoomtype = m_iSndRoomtype;
          }
  
	// HACKHACK -- send the message to display the game title
	if (gDisplayTitle)
	{
		MESSAGE_BEGIN( MSG_ONE, gmsgShowGameTitle, NULL, pev );
		WRITE_BYTE( 0 );
		MESSAGE_END();
		gDisplayTitle = 0;
	}

	if (m_iStartMessage != 0)
	{
		SendStartMessages();
		m_iStartMessage = 0;
	}

	if (pev->health != m_iClientHealth)
	{
		int iHealth = Q_max( pev->health, 0 );  // make sure that no negative health values are sent

		// send "health" update message
		MESSAGE_BEGIN( MSG_ONE, gmsgHealth, NULL, pev );
			WRITE_BYTE( iHealth );
		MESSAGE_END();

		m_iClientHealth = pev->health;
	}

	if (pev->armorvalue != m_iClientBattery)
	{
		m_iClientBattery = pev->armorvalue;

		ASSERT( gmsgBattery > 0 );
		// send "health" update message
		MESSAGE_BEGIN( MSG_ONE, gmsgBattery, NULL, pev );
			WRITE_SHORT( (int)pev->armorvalue);
		MESSAGE_END();
	}

	if (pev->dmg_take || pev->dmg_save || m_bitsHUDDamage != m_bitsDamageType)
	{
		// Comes from inside me if not set
		Vector damageOrigin = GetAbsOrigin();
		// send "damage" message
		// causes screen to flash, and pain compass to show direction of damage
		edict_t *other = pev->dmg_inflictor;
		if ( other )
		{
			CBaseEntity *pEntity = CBaseEntity::Instance(other);
			if ( pEntity )
				damageOrigin = pEntity->Center();
		}

		// only send down damage type that have hud art
		int visibleDamageBits = m_bitsDamageType & DMG_SHOWNHUD;

		MESSAGE_BEGIN( MSG_ONE, gmsgDamage, NULL, pev );
			WRITE_BYTE( pev->dmg_save );
			WRITE_BYTE( pev->dmg_take );
			WRITE_LONG( visibleDamageBits );
			WRITE_COORD( damageOrigin.x );
			WRITE_COORD( damageOrigin.y );
			WRITE_COORD( damageOrigin.z );
		MESSAGE_END();
	
		pev->dmg_take = 0;
		pev->dmg_save = 0;
		m_bitsHUDDamage = m_bitsDamageType;
		
		// Clear off non-time-based damage indicators
		m_bitsDamageType &= DMG_TIMEBASED;
	}

	// Update Flashlight
	if ((m_flFlashLightTime) && (m_flFlashLightTime <= gpGlobals->time))
	{
		if (FlashlightIsOn())
		{
			if (m_iFlashBattery)
			{
				m_flFlashLightTime = FLASH_DRAIN_TIME + gpGlobals->time;
				m_iFlashBattery--;
				
				if (!m_iFlashBattery)
					FlashlightTurnOff();
			}
		}
		else
		{
			if (m_iFlashBattery < 100)
			{
				m_flFlashLightTime = FLASH_CHARGE_TIME + gpGlobals->time;
				m_iFlashBattery++;
			}
			else
				m_flFlashLightTime = 0;
		}

		MESSAGE_BEGIN( MSG_ONE, gmsgFlashBattery, NULL, pev );
		WRITE_BYTE(m_iFlashBattery);
		MESSAGE_END();
	}

	// calculate and update rain fading
	if( m_flRainEndFade > 0.0f )
	{
		if( gpGlobals->time < m_flRainEndFade )
		{
			// we're in fading process
			if( m_flRainNextFadeUpdate <= gpGlobals->time )
			{
				int secondsLeft = m_flRainEndFade - gpGlobals->time + 1;

				m_iRainDripsPerSecond += (m_iRainIdealDripsPerSecond - m_iRainDripsPerSecond) / secondsLeft;
				m_flRainWindX += (m_flRainIdealWindX - m_flRainWindX) / (float)secondsLeft;
				m_flRainWindY += (m_flRainIdealWindY - m_flRainWindY) / (float)secondsLeft;
				m_flRainRandX += (m_flRainIdealRandX - m_flRainRandX) / (float)secondsLeft;
				m_flRainRandY += (m_flRainIdealRandY - m_flRainRandY) / (float)secondsLeft;

				m_flRainNextFadeUpdate = gpGlobals->time + 1; // update once per second
				m_bRainNeedsUpdate = true;

				ALERT( at_aiconsole, "Rain fading: curdrips: %i, idealdrips %i\n", m_iRainDripsPerSecond, m_iRainIdealDripsPerSecond );
			}
		}
		else
		{
			// finish fading process
			m_flRainNextFadeUpdate = 0;
			m_flRainEndFade = 0;

			m_iRainDripsPerSecond = m_iRainIdealDripsPerSecond;
			m_flRainWindX = m_flRainIdealWindX;
			m_flRainWindY = m_flRainIdealWindY;
			m_flRainRandX = m_flRainIdealRandX;
			m_flRainRandY = m_flRainIdealRandY;
			m_bRainNeedsUpdate = true;

			ALERT( at_aiconsole, "Rain fading finished at %i drips\n", m_iRainDripsPerSecond );
		}		
	}

	// send rain message
	if( m_bRainNeedsUpdate )
	{
		// search for env_rain entity
		CBaseEntity *pFind; 
		weather_state_t weather;

		if( Weather_GetGlobal( weather ))
		{
			MESSAGE_BEGIN( MSG_ONE, gmsgRainData, NULL, pev );
				WRITE_SHORT( weather.dripsPerSecond );
				WRITE_COORD( weather.distance );
				WRITE_COORD( 0 );
				WRITE_COORD( 0 );
				WRITE_COORD( 0 );
				WRITE_COORD( 0 );
				WRITE_SHORT( weather.snow ? 1 : 0 );
				WRITE_COORD( weather.height );
			MESSAGE_END();
			m_bRainNeedsUpdate = false;
			return;
		}

		pFind = UTIL_FindEntityByClassname( NULL, "env_rain" );
		if( !FNullEnt( pFind ))
		{
			// rain allowed on this map
			CBaseEntity *pEnt = CBaseEntity::Instance( pFind->edict() );

			float raindistance = pEnt->pev->frags;
			float rainheight = pEnt->pev->origin[2];
			int rainmode = pEnt->pev->impulse;

			// search for constant rain_modifies
			pFind = UTIL_FindEntityByClassname( NULL, "env_rainmodify" );
			while( !FNullEnt( pFind ))
			{
				if( FBitSet( pFind->pev->spawnflags, 1 ))
				{
					// copy settings to player's data and clear fading
					m_iRainDripsPerSecond = pFind->pev->impulse;
					m_flRainWindX = pFind->pev->fuser1;
					m_flRainWindY = pFind->pev->fuser2;
					m_flRainRandX = pFind->pev->fuser3;
					m_flRainRandY = pFind->pev->fuser4;

					m_flRainEndFade = 0;
					break;
				}
				pFind = UTIL_FindEntityByClassname( pFind, "env_rainmodify" );
			}

			MESSAGE_BEGIN( MSG_ONE, gmsgRainData, NULL, pev );
				WRITE_SHORT( m_iRainDripsPerSecond );
				WRITE_COORD( raindistance );
				WRITE_COORD( m_flRainWindX );
				WRITE_COORD( m_flRainWindY );
				WRITE_COORD( m_flRainRandX );
				WRITE_COORD( m_flRainRandY );
				WRITE_SHORT( rainmode );
				WRITE_COORD( rainheight );
			MESSAGE_END();

			if( m_iRainDripsPerSecond )
				ALERT( at_aiconsole, "Sending enabling rain message\n" );
			else
				ALERT( at_aiconsole, "Sending disabling rain message\n" );
		}
		else
		{
			// no rain on this map
			m_iRainDripsPerSecond = 0;
			m_flRainWindX = 0.0f;
			m_flRainWindY = 0.0f;
			m_flRainRandX = 0.0f;
			m_flRainRandY = 0.0f;
			m_iRainIdealDripsPerSecond = 0;
			m_flRainIdealWindX = 0;
			m_flRainIdealWindY = 0;
			m_flRainIdealRandX = 0;
			m_flRainIdealRandY = 0;
			m_flRainEndFade = 0;
			m_flRainNextFadeUpdate = 0;

			ALERT( at_aiconsole, "Clearing rain data\n" );
		}
		m_bRainNeedsUpdate = 0;
	}

	if (m_iTrain & TRAIN_NEW)
	{
		ASSERT( gmsgTrain > 0 );
		// send "health" update message
		MESSAGE_BEGIN( MSG_ONE, gmsgTrain, NULL, pev );
			WRITE_BYTE(m_iTrain & 0xF);
		MESSAGE_END();

		m_iTrain &= ~TRAIN_NEW;
	}

	//
	// New Weapon?
	//
	if (!m_fKnownItem)
	{
		m_fKnownItem = TRUE;

	// WeaponInit Message
	// byte  = # of weapons
	//
	// for each weapon:
	// byte		name str length (not including null)
	// bytes... name
	// byte		Ammo Type
	// byte		Ammo2 Type
	// byte		bucket
	// byte		bucket pos
	// byte		flags	
	// ????		Icons
		
		// Send ALL the weapon info now
		int i;
		m_bSendWeaponLimits = true;	// after the usual ones

		for (i = 0; i < MAX_WEAPONS; i++)
		{
			ItemInfo& II = CBaseWeaponContext::ItemInfoArray[i];

			if ( !II.iId )
				continue;

			const char *pszName;
			if (!II.pszName)
				pszName = "Empty";
			else
				pszName = II.pszName;

			MESSAGE_BEGIN( MSG_ONE, gmsgWeaponList, NULL, pev );  
				WRITE_STRING(pszName);			// string	weapon name
				WRITE_BYTE(GetAmmoIndex(II.pszAmmo1));	// byte		Ammo Type
				WRITE_BYTE(II.iMaxAmmo1);				// byte     Max Ammo 1
				WRITE_BYTE(GetAmmoIndex(II.pszAmmo2));	// byte		Ammo2 Type
				WRITE_BYTE(II.iMaxAmmo2);				// byte     Max Ammo 2
				WRITE_BYTE(II.iSlot);					// byte		bucket
				WRITE_BYTE(II.iPosition);				// byte		bucket pos
				WRITE_BYTE(II.iId);						// byte		id (bit index into m_iWeapons)
				WRITE_BYTE(II.iFlags);					// byte		Flags
			MESSAGE_END();
		}
	}


	SendAmmoUpdate();
	SendInventory();
	ObjectHints_Update( this );
	UpdateObjectives();
	UpdateTeamStatus();
	CheckMessageBoxes();
	if( m_bSendWeaponLimits )
		SendWeaponLimits();

	// Update all the items
	for ( int i = 0; i < MAX_ITEM_TYPES; i++ )
	{
		if ( m_rgpPlayerItems[i] )  // each item updates it's successors
			m_rgpPlayerItems[i]->UpdateClientData( this );
	}

	// Cache and client weapon change
	m_pClientActiveItem = m_pActiveItem;
	m_iClientFOV = m_iFOV;

	// Update Status Bar
	if ( m_flNextSBarUpdateTime < gpGlobals->time )
	{
		UpdateStatusBar();
		MonsterInfo_Update( this );
		m_flNextSBarUpdateTime = gpGlobals->time + 0.2;
	}
}

void CBasePlayer :: SendStartMessages( void )
{
	for( int i = 1; i < gpGlobals->maxEntities; i++ )
	{
		edict_t *pEdict = INDEXENT( i );
		if( !pEdict || pEdict->free || pEdict->v.flags & FL_KILLME )
			continue;

		CBaseEntity *pEntity = CBaseEntity::Instance( pEdict );
		if( !pEntity ) continue;

		pEntity->StartMessage( this );
	}
}

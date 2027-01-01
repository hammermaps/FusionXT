// Copyright (C) 2026 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "weapons.h"
#include "items.h"
#include "user_messages.h"
#include "gamerules.h"
#include "trigger_changelevel.h"
#include "coop.h"
#include "client.h"
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "objective_state.h"

extern void CopyToBodyQue( CBaseEntity *pCorpse );

extern int gEvilImpulse101;

static cvar_t mp_coop_carry = { "mp_coop_carry", "1", FCVAR_SERVER };
static cvar_t mp_coop_keep_on_death = { "mp_coop_keep_on_death", "0", FCVAR_SERVER };
static cvar_t mp_coop_survival = { "mp_coop_survival", "-1", FCVAR_SERVER };
static cvar_t mp_coop_survival_time = { "mp_coop_survival_time", "-1", FCVAR_SERVER };
static cvar_t mp_coop_survival_checkpoint = { "mp_coop_survival_checkpoint", "1", FCVAR_SERVER };
static cvar_t mp_coop_exit_radius = { "mp_coop_exit_radius", "256", FCVAR_SERVER };
static cvar_t mp_coop_exit_timeout = { "mp_coop_exit_timeout", "0", FCVAR_SERVER };

// the exit the players are meeting at
struct exit_t
{
	EHANDLE	trigger;
	bool	touched;		// false: used, the players meet where that was done
	Vector	place;
	float	since;			// when the first one arrived
	float	alone;			// when the last one left, 0: someone is there
	float	nextMessage;
};

static exit_t g_exit;
static bool g_waiting;

static EHANDLE g_checkpoint;

#define SURVIVAL_RESTART_DELAY	5.0f
static float g_reviveTime;	// 0: nobody is waiting to be brought back
static bool g_restarting;

struct weapon_state_t
{
	std::string	name;
	int		clip;
	int		maxClip;
};

struct equipment_t
{
	float	health, armor, maxHealth, maxArmor, armorStrength;
	bool	suit, longJump, ownFlashlight, noSuitLight, nightVision;
	int	flashBattery, radcans, adrenalines, antidotes;
	std::string	playerTemplate, activeWeapon;
	std::vector<weapon_state_t> weapons;
	std::map<std::string, std::pair<int, int>> ammo;	// name -> count, limit of the map
	std::map<std::string, int> inventory;
};

// what was saved on the last level, and what counts on this one
static std::map<std::string, equipment_t> g_saved, g_carried;
// what the dead had, with mp_coop_keep_on_death
static std::map<std::string, equipment_t> g_dead;
// survival: who is dead, and when they come back (0: with the next round)
static std::map<std::string, float> g_fallen;
static std::string g_savedMap;

struct objective_t
{
	std::string	id, text, marker;
};

// the objectives which are open and the journal of the team
static std::vector<objective_t> g_objectives;
static std::vector<std::pair<std::string, std::string>> g_journal;	// section, record

void Coop_RegisterCvars()
{
	CVAR_REGISTER( &mp_coop_carry );
	CVAR_REGISTER( &mp_coop_keep_on_death );
	CVAR_REGISTER( &mp_coop_survival );
	CVAR_REGISTER( &mp_coop_survival_time );
	CVAR_REGISTER( &mp_coop_survival_checkpoint );
	CVAR_REGISTER( &mp_coop_exit_radius );
	CVAR_REGISTER( &mp_coop_exit_timeout );
}

// players of a LAN may share an authentication id
static std::string PlayerKey( CBasePlayer *player )
{
	const char *id = GETPLAYERAUTHID( player->edict( ));
	return std::string( id ? id : "" ) + "|" + STRING( player->pev->netname );
}

static CBasePlayer *ActivePlayer( int index )
{
	CBasePlayer *player = (CBasePlayer *)UTIL_PlayerByIndex( index );
	if( !player || FStringNull( player->pev->netname ) || FBitSet( player->pev->flags, FL_SPECTATOR ) || !player->IsAlive( ))
		return NULL;
	return player;
}

static bool IsAtExit( CBasePlayer *player, CBaseEntity *trigger )
{
	const float radius = mp_coop_exit_radius.value;

	if( !g_exit.touched )
		return ( player->GetAbsOrigin() - g_exit.place ).Length() <= radius;

	// the gap between the two boxes
	Vector gap;
	for( int i = 0; i < 3; i++ )
		gap[i] = Q_max( 0.0f, Q_max( player->pev->absmin[i] - trigger->pev->absmax[i], trigger->pev->absmin[i] - player->pev->absmax[i] ));
	return gap.Length() <= radius;
}

static void CountPlayers( CBaseEntity *trigger, int &present, int &total )
{
	present = total = 0;
	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBasePlayer *player = ActivePlayer( i );
		if( !player )
			continue;
		total++;
		if( IsAtExit( player, trigger ))
			present++;
	}
}

static void SendState( int present, int total, float left )
{
	MESSAGE_BEGIN( MSG_ALL, gmsgCoopExit );
		WRITE_BYTE( present );
		WRITE_BYTE( total );
		WRITE_SHORT( (int)ceil( left ));
	MESSAGE_END();
}

static void EndWaiting()
{
	g_waiting = false;
	g_exit.trigger = (CBaseEntity *)NULL;
	SendState( 0, 0, 0 );
}

bool Coop_HoldExit( CChangeLevel *trigger, CBaseEntity *activator, bool touched )
{
	if( !g_pGameRules->IsCoOp() || mp_coop_exit_radius.value <= 0.0f )
		return false;

	// a script or a relay ends the level on its own
	if( !touched && ( !activator || !activator->IsPlayer( )))
		return false;

	if( g_waiting && g_exit.trigger != NULL )
	{
		int present, total;
		CountPlayers( g_exit.trigger, present, total );
		// another exit counts only if nobody waits at the first one
		if( g_exit.trigger == trigger || present > 0 )
			return true;
	}

	g_exit.trigger = trigger;
	g_exit.touched = touched;
	g_exit.place = activator ? activator->GetAbsOrigin() : g_vecZero;
	g_exit.since = gpGlobals->time;
	g_exit.alone = 0.0f;
	g_exit.nextMessage = 0.0f;
	g_waiting = true;
	Coop_Think();
	return true;
}

static CBasePlayer *TeamMember( int index );

// seconds until a dead player comes back on their own, 0: not before the next round
static float SurvivalTime()
{
	if( mp_coop_survival_time.value >= 0.0f )
		return mp_coop_survival_time.value;
	const CWorld *world = static_cast<CWorld *>( g_pWorld );
	return world ? world->m_flCoopSurvivalTime : 0.0f;
}

static void Revive( CBasePlayer *player )
{
	ALERT( at_aiconsole, "coop: %s is brought back\n", STRING( player->pev->netname ));
	respawn( player, !FBitSet( player->m_afPhysicsFlags, PFLAG_OBSERVER ));
}

bool Coop_Survival()
{
	if( !g_pGameRules->IsCoOp( ))
		return false;
	if( mp_coop_survival.value >= 0.0f )
		return mp_coop_survival.value != 0.0f;
	const CWorld *world = static_cast<CWorld *>( g_pWorld );
	return world && world->m_bCoopSurvival;
}

bool Coop_KeepsOnDeath()
{
	return mp_coop_keep_on_death.value != 0.0f;
}

static void ReviveTeam()
{
	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBasePlayer *player = TeamMember( i );
		if( !player || player->IsAlive() || FBitSet( player->pev->flags, FL_SPECTATOR ))
			continue;
		Revive( player );
	}
}

static void SurvivalThink()
{
	if( !Coop_Survival() || g_restarting )
		return;

	int alive = 0, total = 0;
	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBasePlayer *player = TeamMember( i );
		if( !player || !player->m_fGameHUDInitialized || FBitSet( player->pev->flags, FL_SPECTATOR ))
			continue;
		total++;
		if( player->IsAlive( ))
			alive++;
	}

	// those whose time has come, as long as somebody is still fighting
	for( int i = 1; i <= gpGlobals->maxClients && alive; i++ )
	{
		CBasePlayer *player = TeamMember( i );
		if( !player || player->IsAlive() || !player->m_fGameHUDInitialized )
			continue;
		const auto found = g_fallen.find( PlayerKey( player ));
		if( found != g_fallen.end() && found->second > 0.0f && gpGlobals->time >= found->second )
			Revive( player );
	}

	if( total && !alive && g_reviveTime == 0.0f )
	{
		g_reviveTime = gpGlobals->time + SURVIVAL_RESTART_DELAY;
		UTIL_ShowMessageAll( "The team has fallen" );
		ALERT( at_aiconsole, "coop: the team has fallen\n" );
	}

	if( g_reviveTime == 0.0f || gpGlobals->time < g_reviveTime )
		return;
	g_reviveTime = 0.0f;

	// a new round: a checkpoint which was just reached, or one to go back to
	if( alive || g_checkpoint != NULL )
		ReviveTeam();
	else
	{
		g_restarting = true;
		SERVER_COMMAND( UTIL_VarArgs( "changelevel %s\n", STRING( gpGlobals->mapname )));
	}
}

void Coop_Think()
{
	SurvivalThink();

	if( !g_waiting )
		return;

	CChangeLevel *trigger = (CChangeLevel *)(CBaseEntity *)g_exit.trigger;
	if( !trigger )
	{
		EndWaiting();
		return;
	}

	int present, total;
	CountPlayers( trigger, present, total );

	if( present == 0 )
	{
		if( g_exit.alone == 0.0f )
			g_exit.alone = gpGlobals->time;
		else if( gpGlobals->time - g_exit.alone > 1.0f )
			EndWaiting();
		return;
	}
	g_exit.alone = 0.0f;

	const float timeout = mp_coop_exit_timeout.value;
	const float left = timeout > 0.0f ? g_exit.since + timeout - gpGlobals->time : 0.0f;

	if( present >= total || ( timeout > 0.0f && left <= 0.0f ))
	{
		CBaseEntity *activator = NULL;
		for( int i = 1; i <= gpGlobals->maxClients && !activator; i++ )
		{
			CBasePlayer *player = ActivePlayer( i );
			if( player && IsAtExit( player, trigger ))
				activator = player;
		}
		EndWaiting();
		trigger->ChangeLevelNow( activator );
		return;
	}

	if( gpGlobals->time >= g_exit.nextMessage )
	{
		g_exit.nextMessage = gpGlobals->time + 0.25f;
		SendState( present, total, left );
	}
}

static equipment_t ReadEquipment( CBasePlayer *player )
{
	equipment_t e;

	e.health = player->pev->health;
	e.armor = player->pev->armorvalue;
	e.maxHealth = player->pev->max_health;
	e.maxArmor = player->m_flMaxArmor;
	e.armorStrength = player->m_flArmorStrength;
	e.suit = player->HasWeapon( WEAPON_SUIT );
	e.longJump = player->m_fLongJump != 0;
	e.ownFlashlight = player->m_bOwnFlashlight;
	e.noSuitLight = player->m_bSuitLightRemoved;
	e.nightVision = player->m_bNightVision;
	e.flashBattery = player->m_iFlashBattery;
	e.radcans = player->m_iRadcans;
	e.adrenalines = player->m_iAdrenalines;
	e.antidotes = player->m_rgItems[ITEM_ANTIDOTE];
	if( !FStringNull( player->m_iszPlayerTemplate ))
		e.playerTemplate = STRING( player->m_iszPlayerTemplate );
	if( player->m_pActiveItem )
		e.activeWeapon = STRING( player->m_pActiveItem->pev->classname );

	for( int slot = 0; slot < MAX_ITEM_TYPES; slot++ )
	{
		for( CBasePlayerItem *item = player->m_rgpPlayerItems[slot]; item; item = item->m_pNext )
		{
			CBasePlayerWeapon *weapon = (CBasePlayerWeapon *)item->GetWeaponPtr();
			e.weapons.push_back({ STRING( item->pev->classname ), weapon ? weapon->m_pWeaponContext->m_iClip : -1,
				weapon ? weapon->m_pWeaponContext->m_iMaxClip : 0 });
		}
	}

	for( int i = 1; i < MAX_AMMO_SLOTS; i++ )
	{
		const char *name = CBaseWeaponContext::AmmoInfoArray[i].pszName;
		if( name && ( player->m_rgAmmo[i] != 0 || player->m_iMaxAmmo[i] != 0 ))
			e.ammo[name] = { player->m_rgAmmo[i], player->m_iMaxAmmo[i] };
	}

	for( int i = 0; i < MAX_INVENTORY_ITEMS; i++ )
	{
		if( !FStringNull( player->m_iszInventoryItems[i] ) && player->m_iInventoryCounts[i] > 0 )
			e.inventory[STRING( player->m_iszInventoryItems[i] )] = player->m_iInventoryCounts[i];
	}
	return e;
}

static void GiveEquipment( CBasePlayer *player, const equipment_t &e )
{
	if( !e.playerTemplate.empty( ))
		player->ApplyPlayerTemplate( ALLOC_STRING( e.playerTemplate.c_str( )));

	// no sounds and messages of picked up things
	gEvilImpulse101 = TRUE;
	player->m_bSilentInventory = true;

	if( e.suit )
		player->AddWeapon( WEAPON_SUIT );

	for( const weapon_state_t &saved : e.weapons )
	{
		if( !player->HasNamedPlayerItem( saved.name.c_str( )))
			player->GiveNamedItem( STRING( ALLOC_STRING( saved.name.c_str( ))));
	}

	for( int slot = 0; slot < MAX_ITEM_TYPES; slot++ )
	{
		for( CBasePlayerItem *item = player->m_rgpPlayerItems[slot]; item; item = item->m_pNext )
		{
			CBasePlayerWeapon *weapon = (CBasePlayerWeapon *)item->GetWeaponPtr();
			if( !weapon )
				continue;
			for( const weapon_state_t &saved : e.weapons )
			{
				if( saved.name == STRING( item->pev->classname ))
				{
					weapon->SetMaxClip( saved.maxClip );
					weapon->m_pWeaponContext->m_iClip = saved.clip;
				}
			}
		}
	}

	// the new weapons brought ammunition of their own, which does not count
	for( int i = 1; i < MAX_AMMO_SLOTS; i++ )
	{
		const char *name = CBaseWeaponContext::AmmoInfoArray[i].pszName;
		const auto saved = name ? e.ammo.find( name ) : e.ammo.end();
		player->m_rgAmmo[i] = saved != e.ammo.end() ? saved->second.first : 0;
		player->m_iMaxAmmo[i] = saved != e.ammo.end() ? saved->second.second : 0;
	}
	player->m_bSendWeaponLimits = true;

	for( const auto &item : e.inventory )
		player->SetInventoryItem( ALLOC_STRING( item.first.c_str( )), item.second, true );

	gEvilImpulse101 = FALSE;
	player->m_bSilentInventory = false;

	player->SetMaxHealth( e.maxHealth, false );
	player->SetMaxArmor( e.maxArmor, false );
	player->m_flArmorStrength = e.armorStrength;
	player->pev->health = e.health;
	player->pev->armorvalue = e.armor;
	player->m_bOwnFlashlight = e.ownFlashlight;
	player->m_bSuitLightRemoved = e.noSuitLight;
	player->m_bNightVision = e.nightVision;
	player->m_iFlashBattery = e.flashBattery;
	player->m_iRadcans = e.radcans;
	player->m_iAdrenalines = e.adrenalines;
	player->m_rgItems[ITEM_ANTIDOTE] = e.antidotes;
	if( e.longJump )
		player->SetLongJump( true );
	if( !e.activeWeapon.empty() && player->HasNamedPlayerItem( e.activeWeapon.c_str( )))
		player->SelectItem( e.activeWeapon.c_str( ));
}

void Coop_SaveEquipment( const char *nextMap, int keep )
{
	g_saved.clear();
	g_savedMap = nextMap;
	if( !g_pGameRules->IsCoOp() || ( keep < 0 ? mp_coop_carry.value == 0.0f : keep == 0 ))
		return;

	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		// the dead start with new equipment
		CBasePlayer *player = ActivePlayer( i );
		if( player )
			g_saved[PlayerKey( player )] = ReadEquipment( player );
	}
	if( Coop_KeepsOnDeath( ))
		g_saved.insert( g_dead.begin(), g_dead.end( ));
}

static std::unique_ptr<equipment_t> g_kept;

void Equipment_Keep( CBasePlayer *player )
{
	g_kept = std::make_unique<equipment_t>( ReadEquipment( player ));
}

bool Equipment_GiveBack( CBasePlayer *player )
{
	if( !g_kept )
		return false;
	GiveEquipment( player, *g_kept );
	g_kept.reset();
	return true;
}

void Coop_MapStarted()
{
	g_waiting = false;
	g_checkpoint = (CBaseEntity *)NULL;
	g_reviveTime = 0.0f;
	g_restarting = false;
	g_dead.clear();
	g_fallen.clear();
	g_exit.trigger = (CBaseEntity *)NULL;

	// only the map the exit led to gets it, not one started by hand later
	g_carried.clear();
	if( !stricmp( g_savedMap.c_str(), STRING( gpGlobals->mapname )))
		g_carried.swap( g_saved );
	else
	{
		g_objectives.clear();
		g_journal.clear();
	}
	g_saved.clear();
	g_savedMap.clear();
}

#define SPECTATE_DELAY	2.0f

void Coop_PlayerDied( CBasePlayer *player )
{
	if( Coop_Survival( ))
	{
		player->m_flWatchFrom = gpGlobals->time + SPECTATE_DELAY;
		player->m_hWatched = (CBaseEntity *)NULL;
		const float time = SurvivalTime();
		g_fallen[PlayerKey( player )] = time > 0.0f ? gpGlobals->time + time : 0.0f;
	}
	if( !Coop_KeepsOnDeath( ))
		return;

	equipment_t e = ReadEquipment( player );
	e.health = e.maxHealth;
	g_dead[PlayerKey( player )] = e;
}

bool Coop_RestoreEquipment( CBasePlayer *player )
{
	const std::string key = PlayerKey( player );
	const auto died = g_dead.find( key );
	const auto carried = g_carried.find( key );

	if( died != g_dead.end( ))
	{
		GiveEquipment( player, died->second );
		g_dead.erase( died );
	}
	else if( carried != g_carried.end( ))
	{
		// stays for the next respawn on this level
		GiveEquipment( player, carried->second );
	}
	else return false;

	std::string list;
	for( int slot = 0; slot < MAX_ITEM_TYPES; slot++ )
	{
		for( CBasePlayerItem *item = player->m_rgpPlayerItems[slot]; item; item = item->m_pNext )
		{
			CBasePlayerWeapon *weapon = (CBasePlayerWeapon *)item->GetWeaponPtr();
			list += std::string( " " ) + STRING( item->pev->classname );
			if( weapon && weapon->m_pWeaponContext->m_iClip >= 0 )
				list += "(" + std::to_string( weapon->m_pWeaponContext->m_iClip ) + "+" +
					std::to_string( weapon->PrimaryAmmoIndex() > 0 ? player->m_rgAmmo[weapon->PrimaryAmmoIndex()] : 0 ) + ")";
		}
	}
	ALERT( at_console, "coop: %s keeps health %.0f, armor %.0f,%s\n", STRING( player->pev->netname ), player->pev->health,
		player->pev->armorvalue, list.c_str( ));
	return true;
}

// also the dead and the spectators read along
static CBasePlayer *TeamMember( int index )
{
	CBasePlayer *player = (CBasePlayer *)UTIL_PlayerByIndex( index );
	return player && !FStringNull( player->pev->netname ) ? player : NULL;
}

static string_t NoteString( const std::string &value )
{
	return value.empty() ? iStringNull : ALLOC_STRING( value.c_str( ));
}

static std::string NoteText( string_t value )
{
	return FStringNull( value ) ? "" : STRING( value );
}

void Coop_SetObjective( string_t id, string_t text, int state, string_t marker, bool notify )
{
	auto found = g_objectives.begin();
	while( found != g_objectives.end() && stricmp( found->id.c_str(), STRING( id )))
		++found;

	if( state != OBJECTIVE_OPEN )
	{
		if( found != g_objectives.end( ))
			g_objectives.erase( found );
	}
	else if( found == g_objectives.end( ))
	{
		if( g_objectives.size() < MAX_OBJECTIVES )
			g_objectives.push_back({ STRING( id ), NoteText( text ), NoteText( marker ) });
	}
	else
	{
		if( !FStringNull( text ))
			found->text = STRING( text );
		if( !FStringNull( marker ))
			found->marker = STRING( marker );
	}

	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		if( CBasePlayer *player = TeamMember( i ))
			player->SetObjective( id, text, state, marker, notify );
	}
}

void Coop_AddJournalRecord( string_t section, string_t record, bool notify )
{
	auto found = g_journal.begin();
	while( found != g_journal.end() && stricmp( found->first.c_str(), STRING( section )))
		++found;

	if( FStringNull( record ))
	{
		if( found != g_journal.end( ))
			g_journal.erase( found );
	}
	else if( found != g_journal.end( ))
		found->second = STRING( record );
	else if( g_journal.size() < MAX_JOURNAL_SECTIONS )
		g_journal.push_back({ STRING( section ), STRING( record ) });

	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		if( CBasePlayer *player = TeamMember( i ))
			player->AddJournalRecord( section, record, notify );
	}
}

void Coop_GiveNotes( CBasePlayer *player )
{
	if( g_objectives.empty() && g_journal.empty( ))
		return;

	for( const objective_t &o : g_objectives )
		player->SetObjective( NoteString( o.id ), NoteString( o.text ), OBJECTIVE_OPEN, NoteString( o.marker ), false );
	for( const auto &record : g_journal )
		player->AddJournalRecord( NoteString( record.first ), NoteString( record.second ), false );

	ALERT( at_console, "coop: %s gets %d objectives and %d journal records of the team\n", STRING( player->pev->netname ),
		(int)g_objectives.size(), (int)g_journal.size( ));
}

void Coop_PlayLocalSound( CBasePlayer *player, const char *sample, float volume )
{
	if( !player->IsNetClient() || !player->m_fGameHUDInitialized )
		return;

	MESSAGE_BEGIN( MSG_ONE, gmsgGameSound, NULL, player->pev );
		WRITE_BYTE( 0 );
		WRITE_BYTE( (int)( bound( 0.0f, volume, 1.0f ) * 255.0f ));
		WRITE_STRING( sample );
	MESSAGE_END();
}

int Coop_TargetPlayers( CBaseEntity *activator, CBasePlayer **players )
{
	if( activator && activator->IsPlayer( ))
	{
		players[0] = (CBasePlayer *)activator;
		return 1;
	}

	int count = 0;
	for( int i = 1; i <= ( g_pGameRules->IsCoOp() ? gpGlobals->maxClients : 1 ); i++ )
	{
		CBasePlayer *player = (CBasePlayer *)UTIL_PlayerByIndex( i );
		if( player )
			players[count++] = player;
	}
	if( g_pGameRules->IsCoOp( ))
		ALERT( at_aiconsole, "coop: no player as activator, %d players are meant\n", count );
	return count;
}

void Coop_SetCheckpoint( CBaseEntity *checkpoint )
{
	g_checkpoint = checkpoint;
	// a checkpoint also brings the dead back, unless the server wants them to wait for the next round
	// not at once: this may be a touch in the middle of the physics
	if( Coop_Survival() && mp_coop_survival_checkpoint.value != 0.0f )
		g_reviveTime = gpGlobals->time + 0.1f;
}

// room for a standing player, on this side of the walls
static bool FreePlace( CBaseEntity *checkpoint, CBasePlayer *player, const Vector &place )
{
	TraceResult tr;
	UTIL_TraceLine( checkpoint->GetAbsOrigin(), place, ignore_monsters, checkpoint->edict(), &tr );
	if( tr.flFraction < 1.0f )
		return false;
	UTIL_TraceHull( place, place, dont_ignore_monsters, human_hull, player->edict(), &tr );
	if( tr.fStartSolid || tr.fAllSolid )
		return false;

	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBasePlayer *other = ActivePlayer( i );
		if( other && other != player && ( other->GetAbsOrigin() - place ).Length2D() < 34.0f )
			return false;
	}
	return true;
}

edict_t *Coop_SpawnAtCheckpoint( CBasePlayer *player )
{
	CBaseEntity *checkpoint = g_checkpoint;
	if( !checkpoint )
		return NULL;

	Vector place = checkpoint->GetAbsOrigin() + Vector( 0, 0, 1 );
	bool found = FreePlace( checkpoint, player, place );
	for( int ring = 1; ring <= 3 && !found; ring++ )
	{
		for( int step = 0; step < 8 && !found; step++ )
		{
			const float angle = step * M_PI / 4.0f;
			const Vector spot = checkpoint->GetAbsOrigin() + Vector( cos( angle ), sin( angle ), 0.0f ) * ( ring * 40.0f ) + Vector( 0, 0, 1 );
			if( FreePlace( checkpoint, player, spot ))
			{
				place = spot;
				found = true;
			}
		}
	}

	player->SetAbsOrigin( place );
	player->pev->v_angle = g_vecZero;
	player->SetAbsVelocity( g_vecZero );
	player->SetAbsAngles( Vector( 0, checkpoint->GetAbsAngles().y, 0 ));
	player->pev->punchangle = g_vecZero;
	player->pev->fixangle = TRUE;
	ALERT( at_aiconsole, "coop: %s spawns at the checkpoint \"%s\" (%.0f %.0f %.0f)\n", STRING( player->pev->netname ),
		checkpoint->GetTargetname(), place.x, place.y, place.z );
	return checkpoint->edict();
}

#define SPECTATE_DISTANCE	112.0f

// the next living player from "index" on, in the direction of "step"
static CBasePlayer *NextAlive( int index, int step )
{
	for( int i = 0; i < gpGlobals->maxClients; i++ )
	{
		index = ( index - 1 + step + gpGlobals->maxClients ) % gpGlobals->maxClients + 1;
		CBasePlayer *player = ActivePlayer( index );
		if( player )
			return player;
	}
	return NULL;
}

// what the dead player is told about the one they watch
static void SendWatched( CBasePlayer *player, CBasePlayer *watched )
{
	CBasePlayerItem *item = watched->m_pActiveItem;
	CBasePlayerWeapon *weapon = item ? (CBasePlayerWeapon *)item->GetWeaponPtr() : NULL;
	const int ammo = weapon && weapon->PrimaryAmmoIndex() > 0 ? watched->m_rgAmmo[weapon->PrimaryAmmoIndex()] : -1;

	const auto found = g_fallen.find( PlayerKey( player ));
	const float left = found != g_fallen.end() && found->second > 0.0f ? found->second - gpGlobals->time : 0.0f;

	MESSAGE_BEGIN( MSG_ONE, gmsgCoopWatch, NULL, player->pev );
		WRITE_BYTE( 1 );
		WRITE_STRING( STRING( watched->pev->netname ));
		WRITE_SHORT( (int)ceil( watched->pev->health ));
		WRITE_SHORT( (int)ceil( watched->pev->armorvalue ));
		WRITE_STRING( item ? STRING( item->pev->classname ) : "" );
		WRITE_SHORT( weapon ? weapon->m_pWeaponContext->m_iClip : -1 );
		WRITE_SHORT( ammo );
		WRITE_SHORT( left > 0.0f ? (int)ceil( left ) : 0 );
	MESSAGE_END();
}

void Coop_Spectate( CBasePlayer *player )
{
	if( gpGlobals->time < player->m_flWatchFrom )
		return;

	CBasePlayer *watched = (CBasePlayer *)(CBaseEntity *)player->m_hWatched;
	const bool next = FBitSet( player->m_afButtonPressed, IN_ATTACK ) != 0;
	const bool previous = FBitSet( player->m_afButtonPressed, IN_ATTACK2 ) != 0;
	const bool gone = !watched || !watched->IsAlive();
	if( gone || next || previous )
	{
		// without a living player the view stays where it is
		CBasePlayer *other = NextAlive( watched ? watched->entindex() : player->entindex(), previous && !next ? -1 : 1 );
		if( !other )
			return;
		if( other != watched )
			ALERT( at_aiconsole, "coop: %s watches %s\n", STRING( player->pev->netname ), STRING( other->pev->netname ));
		if( other != watched || next || previous )
			player->m_flWatchHint = 0.0f;
		watched = other;
		player->m_hWatched = other;
	}

	if( !FBitSet( player->m_afPhysicsFlags, PFLAG_OBSERVER ))
	{
		CopyToBodyQue( player );
		player->StartObserver( watched->EyePosition(), watched->pev->v_angle );
	}

	// behind the watched one: the mouse turns around them, nothing else moves the view
	UTIL_MakeVectors( player->m_vecWatchAngles );
	const Vector target = watched->EyePosition() + Vector( 0, 0, 16 );
	TraceResult tr;
	UTIL_TraceLine( target, target - gpGlobals->v_forward * SPECTATE_DISTANCE, ignore_monsters, watched->edict(), &tr );
	player->SetAbsVelocity( g_vecZero );
	UTIL_SetOrigin( player, tr.vecEndPos + gpGlobals->v_forward * 6.0f );

	if( gpGlobals->time >= player->m_flWatchHint )
	{
		player->m_flWatchHint = gpGlobals->time + 0.25f;
		SendWatched( player, watched );
	}
}

void Coop_Revived( CBasePlayer *player )
{
	g_fallen.erase( PlayerKey( player ));

	MESSAGE_BEGIN( MSG_ONE, gmsgCoopWatch, NULL, player->pev );
		WRITE_BYTE( 0 );
	MESSAGE_END();
}

void Coop_PlayerJoined( CBasePlayer *player )
{
	if( !Coop_Survival() || g_fallen.find( PlayerKey( player )) == g_fallen.end( ))
		return;

	ALERT( at_aiconsole, "coop: %s is back and still dead\n", STRING( player->pev->netname ));
	player->RemoveAllItems( TRUE );
	player->pev->health = 0;
	player->pev->deadflag = DEAD_DEAD;
	player->m_flWatchFrom = 0.0f;
	player->m_hWatched = (CBaseEntity *)NULL;
	player->StartObserver( player->GetAbsOrigin(), player->GetAbsAngles( ));
}

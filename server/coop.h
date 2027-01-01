// Copyright (C) 2026 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Level changes of a cooperative game: the players meet at the exit, and take their equipment with them or
// get a new one on the next level.

#pragma once
#include "extdll.h"

class CBaseEntity;
class CBasePlayer;
class CChangeLevel;

#define COOP_MAX_PLAYERS	32

void Coop_RegisterCvars();

// True if the level change has to wait for the other players. It is then made by Coop_Think.
// activator: who touched or used the trigger
bool Coop_HoldExit( CChangeLevel *trigger, CBaseEntity *activator, bool touched );
void Coop_Think();

// before the level is left. keep: -1 as the cvar says, 0 new equipment, 1 keep what the player has
void Coop_SaveEquipment( const char *nextMap, int keep );
// once per map, from ServerActivate
void Coop_MapStarted();
// for a player who appears on the map. False: nothing was carried over for them
bool Coop_RestoreEquipment( CBasePlayer *player );

// health, weapons, ammunition and inventory of a player, kept while the map starts again (map_reload)
void Equipment_Keep( CBasePlayer *player );
// false: nothing was kept
bool Equipment_GiveBack( CBasePlayer *player );

// Objectives and journal belong to the whole team: everyone gets them, whoever triggered them, and they stay
// for players who join later and for the next level.
void Coop_SetObjective( string_t id, string_t text, int state, string_t marker, bool notify );
void Coop_AddJournalRecord( string_t section, string_t record, bool notify );
void Coop_GiveNotes( CBasePlayer *player );

// a sound which the player hears as if it was their own, for radio and announcements
void Coop_PlayLocalSound( CBasePlayer *player, const char *sample, float volume );

// The players something of a map is done to: the one who has triggered it. Without such a one all of a
// cooperative game, else player one. players must have room for COOP_MAX_PLAYERS. Returns their number.
int Coop_TargetPlayers( CBaseEntity *activator, CBasePlayer **players );

// a coop_checkpoint which the team has reached: players spawn there from now on
void Coop_SetCheckpoint( CBaseEntity *checkpoint );
// puts the player there. NULL: there is no checkpoint
edict_t *Coop_SpawnAtCheckpoint( CBasePlayer *player );

// survival: who dies stays dead until the next round, or for the time of "mp_coop_survival_time". "mp_coop_survival", else the worldspawn key "coop_survival"
bool Coop_Survival();
// mp_coop_keep_on_death: who dies comes back with the same equipment
bool Coop_KeepsOnDeath();
// from the rules, while the dead player still has everything
void Coop_PlayerDied( CBasePlayer *player );

// survival, every frame of a dead player: looks over the shoulder of a living one, the attack buttons switch
void Coop_Spectate( CBasePlayer *player );
// a dead player has come back, in whatever way
void Coop_Revived( CBasePlayer *player );
// once per connection: who was dead and reconnects, stays dead
void Coop_PlayerJoined( CBasePlayer *player );

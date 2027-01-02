/*
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

// The link to the map editor: what fires what, and where players and monsters are. Only there if the
// game was started with -devlink <port> -devlink_token <token>, as the editor does.

void DevLink_Frame( void );

// a map has been loaded, also the same one again
void DevLink_MapStart( void );

// every entity of the map, before it spawns: where the map puts it, to find it again in the editor
void DevLink_Parsed( edict_t *ent, int editorId );

// select what the player looks at in the editor, "add" to what is selected there
void DevLink_Pick( CBaseEntity *pPlayer, bool add );

// "whatis": tells the player the editor numbers of what they look at, no editor needed
void DevLink_WhatIs( CBaseEntity *pPlayer );

// called when targets are about to be used
void DevLink_Fire( const char *targetName, CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

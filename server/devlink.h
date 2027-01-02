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

// called when targets are about to be used
void DevLink_Fire( const char *targetName, CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

/*
 * In-game icons, names and boxes of server entities (entity_show).
 * Copyright (C) 2026 PrimeXT contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

void EntityDebug_Init( void );
void EntityDebug_VidInit( void );
void EntityDebug_AddEntities( void );	// sprites and boxes, before the scene is drawn
void EntityDebug_DrawNames( void );	// 2D text, after the scene

// cl_editor_pick: the mouse buttons select in the map editor instead of shooting, see server/devlink.h
void EntityDebug_PickButtons( struct usercmd_s *cmd );
void EntityDebug_DrawPick( void );

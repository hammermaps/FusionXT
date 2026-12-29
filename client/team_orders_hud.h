/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

// wheel and ghost for orders to the team (ai_team_orders)
void TeamOrders_Init( void );
void TeamOrders_VidInit( void );
void TeamOrders_Reset( void );
void TeamOrders_Draw( float timeDelta );
void TeamOrders_Input( void );		// while the wheel is open the mouse chooses
void TeamOrders_AddEntities( void );	// the ghost
bool TeamOrders_Key( int down, int key );	// true: used here

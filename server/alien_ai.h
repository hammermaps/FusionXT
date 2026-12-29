/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

class CBaseMonster;

// ai_aliens: how vortigaunts and alien grunts fight
bool AlienAI_Active( CBaseMonster *monster );
// runs to a place beside, out of the line of the shot; false if there is none
bool AlienAI_SideStep( CBaseMonster *monster );
// runs to a place beside from which the enemy can be seen again
bool AlienAI_Peek( CBaseMonster *monster );
// the one of a group which stays in the open and draws the fire
bool AlienAI_Distracts( CBaseMonster *monster );
void AlienAI_Log( CBaseMonster *monster, const char *what );

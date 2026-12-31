/*
 * Health, armor, ammo and the list of players in the look of the story panels, while the server
 * says so (ai_story_hud). Without it the HUD stays as it is.
 * Copyright (C) 2026 PrimeXT contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

void StoryHud_Init( void );
void StoryHud_Reset( void );
bool StoryHud_Active( void );
// health and armor are to be shown: with the suit, and after death of one who had it
bool StoryHud_Vitals( int health );
void StoryHud_DrawVitals( int health, int armor );
// ai_stamina: the breath of the player, at the bottom in the middle
void StoryHud_DrawStamina( void );
// clip -1: no magazine; reserve and second -1: none
void StoryHud_DrawAmmo( const char *weapon, int clip, int reserve, int second );
// the names of the engine have been read before
void StoryHud_DrawScores( bool teamplay );

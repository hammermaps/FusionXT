/***
*
*	This product contains software technology licensed from Valve LLC.
*	Use, distribution, and modification of this code is restricted to
*	non-commercial enhancements to products from Valve LLC (Half-Life SDK license).
*
*	Ported from halflife-featureful (dlls/mapconfig.cpp).
*
***/
#pragma once

class CBasePlayer;

// Gives the player what maps/<map>.cfg and the unnamed game_player_settings of the map
// say. Once per player, when it first appears on a map which it did not load from a save.
void MapConfig_ApplyToPlayer( CBasePlayer *player );

// Cooperative game: maps/<map>.cfg, else coop_loadout.cfg. False if there is neither.
bool MapConfig_ApplyFile( CBasePlayer *player );

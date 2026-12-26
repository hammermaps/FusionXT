/*
player_templates.h - templates of the player (templates/player.json), set by the entity player_template
Copyright (C) 2026 PrimeXT contributors
Derived from halflife-featureful, Half Life 1 SDK license (LICENSES/Half-Life-1-SDK.txt):
Half Life 1 SDK Copyright(c) Valve Corp. Free distribution only.
SPDX-License-Identifier: LicenseRef-Half-Life-1-SDK
*/

#pragma once
#include "config_file.h"
#include <array>
#include <map>
#include <optional>
#include <set>
#include <string>

class CBasePlayer;

struct player_template_t
{
	enum HevDead { HEV_DEAD_USUAL, HEV_DEAD_ALWAYS, HEV_DEAD_SUIT, HEV_DEAD_NEVER };

	std::string				entTemplate;			// of templates/entities.json: sounds, visuals
	float					maxSpeed = 0.0f;		// 0: usual
	std::optional<bool>		suitSentences;
	std::optional<bool>		nosuitHealthCharger;
	HevDead					hevDead = HEV_DEAD_USUAL;
	std::set<std::string, config::NoCase>	allowed, prohibited;	// class names of items and weapons

	// HUD: without a value the player's own colors stay
	std::optional<std::array<int, 3>>	hudColor, hudColorNoSuit, hudColorCritical;
	bool					hudWithoutSuit = false;

	struct view_models_t
	{
		std::string		view, detonator;	// of the satchel charges
	};
	std::map<std::string, view_models_t, config::NoCase>	weapons;	// by class name
};

void PlayerTemplates_Load( void );

// the template of the player, nullptr without one. The name "default" counts for everyone without a name.
const player_template_t *PlayerTemplate( const CBasePlayer *player );
bool PlayerTemplates_Exists( const char *name );
// the view model this player sees instead of "model", or "model"
const char *PlayerTemplates_ViewModel( const CBasePlayer *player, const char *classname, const char *model );
bool PlayerTemplates_AllowsItem( const CBasePlayer *player, const char *classname );

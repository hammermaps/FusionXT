/*
hud_sprite_set.cpp - the sprite lists of the HUD: sprites/hud.json and sprites/weapon_*.json
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "hud_sprite_set.h"

static const char *HUD_SPRITE_SCHEMA = R"({
	"type": "object",
	"patternProperties": {
		"^[0-9]+$": {
			"type": "object",
			"additionalProperties": {
				"type": "array",
				"items": [ { "type": "string", "minLength": 1, "maxLength": 63 }, { "type": "integer" }, { "type": "integer" }, { "type": "integer" }, { "type": "integer" } ],
				"minItems": 5,
				"maxItems": 5
			}
		}
	},
	"additionalProperties": false
})";

bool ReadHudSprites( std::string_view text, std::string_view fileName, std::vector<HudSpriteEntry> &list, config::ErrorList &errors )
{
	rapidjson::Document document;

	if( !config::ParseJson( document, text, HUD_SPRITE_SCHEMA, fileName, errors ))
		return false;

	for( const auto &resolution : document.GetObject( ))
	{
		int res = 0;
		if( !config::ParseInteger( resolution.name.GetString(), res ))
			continue;

		for( const auto &sprite : resolution.value.GetObject( ))
		{
			const auto &values = sprite.value;
			list.push_back( { sprite.name.GetString(), values[0].GetString(), res,
				values[1].GetInt(), values[2].GetInt(), values[3].GetInt(), values[4].GetInt() } );
		}
	}
	return true;
}

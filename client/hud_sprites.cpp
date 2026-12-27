/*
hud_sprites.cpp - loading of the sprite lists of the HUD
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "hud.h"
#include "utils.h"
#include "hud_sprites.h"
#include "hud_sprite_set.h"
#include <map>

client_sprite_t *HudSprites_Get( const char *name, int *count )
{
	static std::map<std::string, std::vector<client_sprite_t>, config::NoCase> cache;

	auto found = cache.find( name );
	if( found == cache.end( ))
	{
		std::vector<client_sprite_t> &sprites = cache[name];
		found = cache.find( name );

		char path[256];
		Q_snprintf( path, sizeof( path ), "sprites/%s.json", name );

		int length = 0;
		char *file = (char *)gEngfuncs.COM_LoadFile( path, 5, &length );
		if( file )
		{
			std::vector<HudSpriteEntry> entries;
			config::ErrorList errors;
			ReadHudSprites( std::string_view( file, length ), path, entries, errors );
			gEngfuncs.COM_FreeFile( file );
			for( const std::string &message : errors.Messages( ))
				gEngfuncs.Con_Printf( "^1Error:^7 %s\n", message.c_str( ));

			for( const HudSpriteEntry &entry : entries )
			{
				client_sprite_t sprite = {};
				Q_strncpy( sprite.szName, entry.name.c_str(), sizeof( sprite.szName ));
				Q_strncpy( sprite.szSprite, entry.sprite.c_str(), sizeof( sprite.szSprite ));
				sprite.iRes = entry.res;
				sprite.rc.left = entry.x;
				sprite.rc.top = entry.y;
				sprite.rc.right = entry.x + entry.width;
				sprite.rc.bottom = entry.y + entry.height;
				sprites.push_back( sprite );
			}
		}
	}

	*count = (int)found->second.size();
	return found->second.empty() ? NULL : found->second.data();
}

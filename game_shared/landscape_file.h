/*
landscape_file.h - reads maps/<map>_land.json, the layers of the landscapes of a map
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "config_file.h"
#include <rapidjson/document.h>
#include <string>
#include <vector>

// { "landscapes": { "<name>": { "indexMap": "...", "diffuseMap": "...",
//                   "layers": [ "textures/a", ... ], "tessSize": 64, "texScale": 1.0 } } }
struct landscape_desc_t
{
	std::string name;
	std::string indexMap;
	std::string diffuseMap;
	std::vector<std::string> layers;	// an empty text leaves the layer out
	int tessSize = 0;			// 0: not given
	float texScale = 0.0f;			// 0: not given
};

inline bool ReadLandscapes( std::string_view text, std::string_view fileName, std::vector<landscape_desc_t> &out, config::ErrorList &errors )
{
	static const char *schema = R"({
		"type": "object",
		"properties": {
			"landscapes": { "type": "object", "additionalProperties": {
				"type": "object",
				"properties": {
					"indexMap": { "type": "string" }, "diffuseMap": { "type": "string" },
					"layers": { "type": "array", "items": { "type": "string" } },
					"tessSize": { "type": "integer" }, "texScale": { "type": "number" }
				},
				"additionalProperties": false
			} }
		},
		"required": [ "landscapes" ]
	})";

	rapidjson::Document document;
	if( !config::ParseJson( document, text, schema, fileName, errors ))
		return false;

	for( const auto &member : document["landscapes"].GetObject( ))
	{
		const rapidjson::Value &source = member.value;
		landscape_desc_t entry;
		entry.name = member.name.GetString();
		if( source.HasMember( "indexMap" ))
			entry.indexMap = source["indexMap"].GetString();
		if( source.HasMember( "diffuseMap" ))
			entry.diffuseMap = source["diffuseMap"].GetString();
		if( source.HasMember( "layers" ))
		{
			for( const auto &layer : source["layers"].GetArray( ))
				entry.layers.push_back( layer.GetString( ));
		}
		if( source.HasMember( "tessSize" ))
			entry.tessSize = source["tessSize"].GetInt();
		if( source.HasMember( "texScale" ))
			entry.texScale = source["texScale"].GetFloat();
		out.push_back( std::move( entry ));
	}
	return true;
}

/*
footprint_set.cpp - which models leave footprints in the snow, read from a JSON file
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "footprint_set.h"

namespace footprints
{

static const char *SCHEMA = R"({
	"type": "object",
	"additionalProperties": {
		"type": "object",
		"properties": {
			"shape": { "enum": ["boot", "claw", "paw", "none"] },
			"size": { "type": "number", "minimum": 0.2, "maximum": 6 },
			"stride": { "type": "number", "minimum": 8, "maximum": 300 },
			"spread": { "type": "number", "minimum": 0, "maximum": 100 }
		},
		"additionalProperties": false
	}
})";

bool FootprintSet::Load( std::string_view text, std::string_view fileName, config::ErrorList &errors )
{
	rapidjson::Document document;
	if( !config::ParseJson( document, text, SCHEMA, fileName, errors ))
		return false;

	m_feet.clear();
	for( const auto &member : document.GetObject( ))
	{
		Foot foot;
		const auto &value = member.value;
		if( value.HasMember( "shape" ))
		{
			const std::string_view shape = value["shape"].GetString();
			foot.shape = shape == "claw" ? SHAPE_CLAW : shape == "paw" ? SHAPE_PAW : shape == "none" ? SHAPE_NONE : SHAPE_BOOT;
		}
		if( value.HasMember( "size" ))
			foot.size = value["size"].GetFloat();
		if( value.HasMember( "stride" ))
			foot.stride = value["stride"].GetFloat();
		if( value.HasMember( "spread" ))
			foot.spread = value["spread"].GetFloat();
		m_feet[member.name.GetString()] = foot;
	}
	return true;
}

const Foot *FootprintSet::Find( std::string_view modelPath ) const
{
	const size_t slash = modelPath.find_last_of( "/\\" );
	if( slash != std::string_view::npos )
		modelPath.remove_prefix( slash + 1 );
	modelPath = modelPath.substr( 0, modelPath.rfind( '.' ));

	const auto found = m_feet.find( modelPath );
	if( found == m_feet.end() || found->second.shape == SHAPE_NONE )
		return nullptr;
	return &found->second;
}

}

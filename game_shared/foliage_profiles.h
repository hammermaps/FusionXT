/*
foliage_profiles.h - which plants grow on which texture
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "config_file.h"
#include <rapidjson/document.h>
#include <map>
#include <string>
#include <vector>

// windows.h turns the method of rapidjson into GetObjectA
#ifdef GetObject
#undef GetObject
#endif

// Reads scripts/foliage.json and maps/<map>_foliage.json, the second one adds to the
// first one and wins. The renderer places the plants, the server only needs the models.
//
//   { "profiles": { "<name>": [ { "model": "...", "density": 260, "minScale": 0.7, "maxScale": 1.4,
//                                 "seed": 10, "groups": 900 }, { "include": "<profile>", "factor": 0.5 } ] },
//     "textures": { "<texture>": { "profile": "<name or none>", "factor": 1 } } }
//
// A preset is a file of the same format in scripts/foliage/, it is read last. "use" gives its
// profile to all textures which grow something. "preset" in the file of a map picks one.
//
// "floating": the plant lies on water instead of growing on solid ground.
//
// "trunks": { "<model>": radius } at the top of a file makes the stem of that plant solid.
//
// density: plants per 1024 x 1024 units, groups: size of the groups in units, 0 is an even spread
// Keeps bushes and trees from growing into each other: plants whose model reaches further than
// MIN_REACH from its origin keep a distance. utils/pxmaptools/Foliage/Scene.cs does the same.
class CFoliageSpacing
{
public:
	static constexpr float MIN_REACH = 28.0f;	// smaller ones are grass and flowers
	static constexpr float SHARE = 0.65f;		// crowns may overlap a bit

	// false: there is already a plant, else the place is taken now
	bool Take( float x, float y, float z, float reach )
	{
		if( reach <= MIN_REACH )
			return true;
		const float range = ( reach + m_widest ) * SHARE;
		for( int cx = Cell( x - range ); cx <= Cell( x + range ); cx++ )
		{
			for( int cy = Cell( y - range ); cy <= Cell( y + range ); cy++ )
			{
				const auto found = m_cells.find( Key( cx, cy ));
				if( found == m_cells.end( ))
					continue;
				for( const place_t &other : found->second )
				{
					const float dx = x - other.x, dy = y - other.y, distance = ( reach + other.reach ) * SHARE;
					// another floor of the map does not count
					if( dx * dx + dy * dy < distance * distance && z - other.z < 256.0f && other.z - z < 256.0f )
						return false;
				}
			}
		}
		Add( x, y, z, reach );
		return true;
	}

	// a plant which stands there in any case
	void Add( float x, float y, float z, float reach )
	{
		if( reach <= MIN_REACH )
			return;
		m_cells[Key( Cell( x ), Cell( y ))].push_back( { x, y, z, reach } );
		if( reach > m_widest )
			m_widest = reach;
	}

private:
	struct place_t { float x, y, z, reach; };

	static int Cell( float v ) { return static_cast<int>( v / 256.0f + 4096.0f ); }
	static long long Key( int x, int y ) { return ( static_cast<long long>( x ) << 32 ) ^ static_cast<unsigned int>( y ); }

	std::map<long long, std::vector<place_t>> m_cells;
	float m_widest = 0.0f;
};

class CFoliageProfiles
{
public:
	struct plant_t
	{
		std::string	model;	// or the name of an included profile
		bool		include = false;
		float		density = 1.0f;	// plants per 1024 x 1024 units
		float		minScale = 1.0f;
		float		maxScale = 1.0f;
		int		seed = 1;
		float		groups = 0.0f;	// units, 0 is an even spread
		bool		floating = false;
	};

	struct texture_t
	{
		std::string	name;
		std::string	profile;
		float		density = 1.0f;
	};

	std::vector<texture_t>	textures;
	std::map<std::string, float> trunks;	// by model, lower case
	std::string		use;	// profile for all textures, empty: each one has its own
	std::string		preset;	// name of a file in scripts/foliage/

	// adds the profiles and textures of one file, later ones win; false: the file does not fit the schema
	bool Parse( std::string_view text, std::string_view fileName, config::ErrorList &errors )
	{
		static const char *schema = R"({
			"type": "object",
			"properties": {
				"use": { "type": "string" },
				"preset": { "type": "string" },
				"profiles": { "type": "object", "additionalProperties": { "type": "array", "items": {
					"type": "object",
					"properties": {
						"model": { "type": "string" }, "include": { "type": "string" }, "factor": { "type": "number" },
						"density": { "type": "number" }, "minScale": { "type": "number" }, "maxScale": { "type": "number" },
						"seed": { "type": "integer" }, "groups": { "type": "number" }, "floating": { "type": "boolean" }
					},
					"additionalProperties": false
				} } },
				"trunks": { "type": "object", "additionalProperties": { "type": "number" } },
				"textures": { "type": "object", "additionalProperties": {
					"type": "object",
					"properties": { "profile": { "type": "string" }, "factor": { "type": "number" } },
					"required": [ "profile" ],
					"additionalProperties": false
				} }
			},
			"additionalProperties": false
		})";

		rapidjson::Document document;
		if( !config::ParseJson( document, text, schema, fileName, errors ))
			return false;

		if( document.HasMember( "use" ))
			use = Lower( document["use"].GetString( ));
		if( document.HasMember( "preset" ))
			preset = Lower( document["preset"].GetString( ));

		if( document.HasMember( "profiles" ))
		{
			for( const auto &profile : document["profiles"].GetObject( ))
			{
				std::vector<plant_t> &plants = m_profiles[Lower( profile.name.GetString( ))];
				plants.clear();
				for( const auto &source : profile.value.GetArray( ))
				{
					plant_t plant;
					if( source.HasMember( "include" ))
					{
						plant.include = true;
						plant.model = Lower( source["include"].GetString( ));
						plant.density = Number( source, "factor", 1.0f );
					}
					else if( source.HasMember( "model" ))
					{
						plant.model = source["model"].GetString();
						plant.density = Number( source, "density", 1.0f );
						plant.minScale = Number( source, "minScale", 1.0f );
						plant.maxScale = Number( source, "maxScale", plant.minScale );
						plant.seed = source.HasMember( "seed" ) ? source["seed"].GetInt() : int( plants.size() + 1 );
						plant.groups = Number( source, "groups", 0.0f );
						plant.floating = source.HasMember( "floating" ) && source["floating"].GetBool();
					}
					else
					{
						errors.Add( fileName, 0, std::string( profile.name.GetString( )) + ": a plant needs \"model\" or \"include\"" );
						continue;
					}
					plants.push_back( plant );
				}
			}
		}

		if( document.HasMember( "trunks" ))
		{
			for( const auto &source : document["trunks"].GetObject( ))
				trunks[Lower( source.name.GetString( ))] = source.value.GetFloat();
		}

		if( document.HasMember( "textures" ))
		{
			for( const auto &source : document["textures"].GetObject( ))
			{
				texture_t entry;
				entry.name = source.name.GetString();
				entry.profile = Lower( source.value["profile"].GetString( ));
				entry.density = Number( source.value, "factor", 1.0f );
				bool known = false;
				for( texture_t &other : textures )
				{
					if( Lower( other.name ) != Lower( entry.name ))
						continue;
					other = entry;
					known = true;
				}
				if( !known )
					textures.push_back( entry );
			}
		}
		return true;
	}

	// radius of the solid trunk of a model at scale 1, 0: one walks through
	float Trunk( const std::string &model ) const
	{
		const auto it = trunks.find( Lower( model ));
		return it == trunks.end() ? 0.0f : it->second;
	}

	// all plants of a profile, false if it doesn't exist
	bool Find( const std::string &profile, float density, std::vector<plant_t> &out, int depth = 0 ) const
	{
		const auto it = m_profiles.find( Lower( profile ));
		if( it == m_profiles.end() || depth > 8 )
			return false;

		bool found = true;
		for( plant_t plant : it->second )
		{
			if( plant.include )
			{
				found = Find( plant.model, density * plant.density, out, depth + 1 ) && found;
				continue;
			}
			plant.density *= density;
			out.push_back( plant );
		}
		return found;
	}

	std::vector<std::string> Models( void ) const
	{
		std::map<std::string, bool> models;
		for( const auto &profile : m_profiles )
		{
			for( const plant_t &plant : profile.second )
			{
				if( !plant.include )
					models[plant.model] = true;
			}
		}
		std::vector<std::string> out;
		for( const auto &model : models )
			out.push_back( model.first );
		return out;
	}

	std::vector<std::string> Names( void ) const
	{
		std::vector<std::string> out;
		for( const auto &profile : m_profiles )
			out.push_back( profile.first );
		return out;
	}

private:
	static std::string Lower( std::string text )
	{
		for( char &c : text )
		{
			if( c >= 'A' && c <= 'Z' )
				c += 'a' - 'A';
		}
		return text;
	}

	static float Number( const rapidjson::Value &object, const char *key, float value )
	{
		return object.HasMember( key ) ? object[key].GetFloat() : value;
	}

	std::map<std::string, std::vector<plant_t>> m_profiles;
};

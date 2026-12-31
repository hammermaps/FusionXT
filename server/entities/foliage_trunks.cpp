/*
foliage_trunks.cpp - solid stems of the plants the renderer scatters
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

// The places are computed like in gl_foliage.cpp. A large map has thousands of trees, too
// many for the network: only those next to players and monsters are entities.

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "foliage_trunks.h"
#include "env_static.h"
#include "foliage_scatter.h"
#include "com_model.h"
#include "physic.h"
#include "worldformat/pxwm.h"
#include <algorithm>
#include <map>
#include <unordered_map>

namespace
{

constexpr float TRUNK_REACH = 384.0f;	// trunks closer to a player or monster are solid
constexpr float TRUNK_HEIGHT = 96.0f;	// at scale 1
constexpr float TRUNK_CELL = 512.0f;
constexpr size_t MAX_PLANTS = 65536;
constexpr int MAX_TRUNKS = 192;

class CFoliageTrunk : public CBaseEntity
{
public:
	void Spawn( void ) override
	{
		pev->movetype = MOVETYPE_NONE;
		pev->solid = SOLID_BBOX;
		// entities which are not drawn are not sent, the player could not predict them
		SET_MODEL( edict(), "sprites/null.spr" );
		pev->rendermode = kRenderTransTexture;
		pev->renderamt = 0;
	}
	int ObjectCaps( void ) override { return FCAP_DONT_SAVE; }
};

LINK_ENTITY_TO_CLASS( foliage_trunk, CFoliageTrunk );

struct plant_t
{
	Vector origin;
	float yaw, scale, reach, trunk;
};

struct trunk_t
{
	Vector origin;
	float radius, height;
	EHANDLE entity;
	int wanted;	// pass in which someone was near
};

std::vector<trunk_t> g_trunks;
std::unordered_map<uint64_t, std::vector<int>> g_cells;
std::vector<int> g_solid;
float g_next;
int g_pass;
bool g_bodies;	// the physics engine knows the trunks

uint64_t CellKey( int x, int y )
{
	return ( uint64_t( uint32_t( x )) << 32 ) | uint32_t( y );
}

// someone who stands there already would be stuck in the trunk
bool IsTaken( const trunk_t &trunk )
{
	for( int i = 1; i < gpGlobals->maxEntities; i++ )
	{
		edict_t *edict = INDEXENT( i );
		if( !edict || edict->free || !( edict->v.flags & ( FL_CLIENT|FL_MONSTER )) || edict->v.health <= 0
			|| edict->v.solid == SOLID_NOT || edict->v.movetype == MOVETYPE_NOCLIP )
			continue;
		const Vector mins = edict->v.origin + edict->v.mins, maxs = edict->v.origin + edict->v.maxs;
		if( mins.x < trunk.origin.x + trunk.radius && maxs.x > trunk.origin.x - trunk.radius
			&& mins.y < trunk.origin.y + trunk.radius && maxs.y > trunk.origin.y - trunk.radius
			&& mins.z < trunk.origin.z + trunk.height && maxs.z > trunk.origin.z )
			return true;
	}
	return false;
}

void MakeSolid( int num )
{
	trunk_t &trunk = g_trunks[num];
	if( (CBaseEntity *)trunk.entity || IsTaken( trunk ))
		return;
	CBaseEntity *entity = CBaseEntity::Create( (char *)"foliage_trunk", trunk.origin, g_vecZero );
	if( !entity )
		return;
	UTIL_SetSize( entity->pev, Vector( -trunk.radius, -trunk.radius, -8.0f ), Vector( trunk.radius, trunk.radius, trunk.height ));
	UTIL_SetOrigin( entity, trunk.origin );
	trunk.entity = entity;
	g_solid.push_back( num );
}

// things in flight hit trees far away from all players, too
bool IsFlying( const entvars_t &v )
{
	return ( v.movetype == MOVETYPE_FLY || v.movetype == MOVETYPE_FLYMISSILE || v.movetype == MOVETYPE_TOSS || v.movetype == MOVETYPE_BOUNCE )
		&& v.velocity.Length() > 100.0f;
}

// how far the plant reaches from its origin, 0: no usable model
float ModelReach( const std::string &name )
{
	int length = 0;
	byte *file = LOAD_FILE( name.c_str(), &length );
	if( !file )
		return 0.0f;
	const studiohdr_t *header = (const studiohdr_t *)file;
	float side = 0.0f;
	if( length > (int)sizeof( studiohdr_t ) && header->ident == IDSTUDIOHEADER )
	{
		std::vector<matrix3x4> bones;
		for( int i = 0; i < header->numbones; i++ )
			bones.push_back( foliage::Bone( header, i ));
		const bool weighted = FBitSet( header->flags, STUDIO_HAS_BONEWEIGHTS );
		const mstudiobodyparts_t *parts = (const mstudiobodyparts_t *)( file + header->bodypartindex );
		int numLods = 1;
		for( int i = 0; i < header->numbodyparts; i++ )
		{
			if( !Q_stricmp( parts[i].name, "studioLOD" ))
				numLods = bound( 1, parts[i].nummodels, 4 );
		}
		side = 1.0f;
		for( int i = 0; i < header->numbodyparts; i++ )
		{
			const bool isLod = !Q_stricmp( parts[i].name, "studioLOD" );
			for( int lod = 0; parts[i].nummodels > 0 && lod < ( isLod ? numLods : 1 ); lod++ )
			{
				const mstudiomodel_t *sub = (const mstudiomodel_t *)( file + parts[i].modelindex ) + lod;
				const Vector *positions = (const Vector *)( file + sub->vertindex );
				const byte *vertBone = file + sub->vertinfoindex;
				for( int v = 0; v < sub->numverts; v++ )
				{
					const Vector at = weighted ? positions[v] : bones[vertBone[v]].VectorTransform( positions[v] );
					side = Q_max( side, at.Length2D( ));
				}
			}
		}
	}
	FREE_FILE( file );
	return side;
}

void ReadProfiles( CFoliageProfiles &profiles, const char *name )
{
	int length = 0;
	char *file = (char *)LOAD_FILE( name, &length );
	if( !file )
		return;
	config::ErrorList errors;	// the client reports them
	profiles.Parse( std::string_view( file, length ), name, errors );
	FREE_FILE( file );
}

const char *Value( const pxwm::Entity &entity, const char *key )
{
	for( const auto &kv : entity.keyvalues )
	{
		if( !Q_stricmp( kv.first.c_str(), key ))
			return kv.second.c_str();
	}
	return "";
}

// calls found( num ) for the trunks between two points, widening the radius by the factor
template<class Found>
void TrunksOnLine( const Vector &start, const Vector &end, float wide, float width, Found found )
{
	const float dx = end.x - start.x, dy = end.y - start.y;
	const float length = dx * dx + dy * dy;
	const int x0 = (int)floor(( Q_min( start.x, end.x ) - 32.0f ) / TRUNK_CELL ), x1 = (int)floor(( Q_max( start.x, end.x ) + 32.0f ) / TRUNK_CELL );
	const int y0 = (int)floor(( Q_min( start.y, end.y ) - 32.0f ) / TRUNK_CELL ), y1 = (int)floor(( Q_max( start.y, end.y ) + 32.0f ) / TRUNK_CELL );
	for( int x = x0; x <= x1; x++ )
	{
		for( int y = y0; y <= y1; y++ )
		{
			const auto cell = g_cells.find( CellKey( x, y ));
			if( cell == g_cells.end( ))
				continue;
			for( int num : cell->second )
			{
				const trunk_t &trunk = g_trunks[num];
				float t = length > 0.0f ? (( trunk.origin.x - start.x ) * dx + ( trunk.origin.y - start.y ) * dy ) / length : 0.0f;
				t = bound( 0.0f, t, 1.0f );
				const float px = start.x + dx * t - trunk.origin.x, py = start.y + dy * t - trunk.origin.y;
				const float z = start.z + ( end.z - start.z ) * t - trunk.origin.z;
				const float reach = trunk.radius * wide + width;
				if( px * px + py * py <= reach * reach && z >= -32.0f && z <= trunk.height + 32.0f )
					found( num );
			}
		}
	}
}

}

bool FoliageTrunks_Blocks( const Vector &start, const Vector &end, float width )
{
	bool blocked = false;
	if( !g_trunks.empty( ))
		TrunksOnLine( start, end, 1.0f, width, [&]( int num )
		{
			// whoever stands inside of one looks out of it
			const trunk_t &trunk = g_trunks[num];
			if(( start - trunk.origin ).Length2D() > trunk.radius && ( end - trunk.origin ).Length2D() > trunk.radius )
				blocked = true;
		} );
	return blocked;
}

void FoliageTrunks_Load( const char *map )
{
	g_trunks.clear();
	g_cells.clear();
	g_solid.clear();
	g_next = 0.0f;
	g_bodies = false;

	int length = 0;
	byte *file = LOAD_FILE( UTIL_VarArgs( "maps/%s.pxwm", map ), &length );
	if( !file )
		return;	// only PXWM maps grow plants

	CFoliageProfiles profiles;
	ReadProfiles( profiles, "scripts/foliage.json" );
	ReadProfiles( profiles, UTIL_VarArgs( "maps/%s_foliage.json", map ));
	const char *chosen = CVAR_GET_STRING( "r_foliage_preset" );
	const std::string preset = chosen && chosen[0] ? std::string( chosen ) : profiles.preset;
	if( !preset.empty() && preset != "none" )
		ReadProfiles( profiles, UTIL_VarArgs( "scripts/foliage/%s.json", preset.c_str( )));

	pxwm::World world;
	std::string error;
	const bool parsed = !profiles.trunks.empty() && pxwm::ParseBytes( file, length, world, error );
	FREE_FILE( file );
	if( !parsed )
		return;

	std::map<std::string, float> reaches;
	auto Reach = [&]( const std::string &model )
	{
		auto it = reaches.find( model );
		if( it == reaches.end( ))
			it = reaches.emplace( model, ModelReach( model )).first;
		return it->second;
	};

	// plants set in the map
	std::vector<plant_t> plants;
	std::map<uint64_t, bool> movable;	// objects of brush entities carry no plants
	for( const pxwm::Entity &entity : world.entities )
	{
		if( Value( entity, "model" )[0] == '*' && atoi( Value( entity, "model" ) + 1 ) > 0 )
			movable[entity.id] = true;
		const char *model = Value( entity, "model" );
		if( entity.classname != "env_foliage" || !model[0] || Reach( model ) <= 0.0f )
			continue;
		plant_t plant = { g_vecZero, 0.0f, 1.0f, Reach( model ), profiles.Trunk( model ) };
		const char *origin = Value( entity, "origin" );
		if( origin[0] )
			UTIL_StringToVector( (float *)&plant.origin, origin );
		if( atof( Value( entity, "scale" )) > 0.0f )
			plant.scale = bound( 0.01f, (float)atof( Value( entity, "scale" )), 16.0f );
		plants.push_back( plant );
	}
	const size_t placed = plants.size();

	std::map<uint32_t, std::string> textures;
	for( const pxwm::Material &material : world.materials )
		textures[material.id] = !material.base_texture.empty() ? material.base_texture : material.name;
	std::map<uint64_t, Vector> origins;
	for( const pxwm::Cell &cell : world.cells )
		origins[cell.id] = Vector( (float)cell.origin[0], (float)cell.origin[1], (float)cell.origin[2] );

	uint32_t line = 0;
	for( const CFoliageProfiles::texture_t &texture : profiles.textures )
	{
		std::string name = texture.profile;
		const char *wanted = CVAR_GET_STRING( "r_foliage_profile" );
		if( wanted && wanted[0] )
			name = wanted;
		else if( !profiles.use.empty() && name != "none" )
			name = profiles.use;
		std::vector<CFoliageProfiles::plant_t> found;
		if( name == "none" )
			continue;
		profiles.Find( name, texture.density, found );

		for( const CFoliageProfiles::plant_t &entry : found )
		{
			++line;
			// plants on water have no stem and don't crowd the trees
			const float reach = entry.floating ? 0.0f : Reach( entry.model );
			if( reach <= 0.0f )
				continue;
			const float trunk = profiles.Trunk( entry.model );
			for( const pxwm::Mesh &mesh : world.meshes )
			{
				if( movable.count( mesh.owner_id ))
					continue;
				const auto cell = origins.find( mesh.cell_id );
				const Vector base = cell != origins.end() ? cell->second : g_vecZero;
				for( const pxwm::Submesh &sm : mesh.submeshes )
				{
					const auto material = textures.find( sm.material_id );
					if( material == textures.end() || Q_stricmp( material->second.c_str(), texture.name.c_str( ))
						|| size_t( sm.first_index ) + sm.index_count > mesh.indices.size( ))
						continue;
					for( uint32_t k = sm.first_index; k + 2 < sm.first_index + sm.index_count; k += 3 )
					{
						const uint32_t a = mesh.indices[k], b = mesh.indices[k+1], c = mesh.indices[k+2];
						if( a >= mesh.vertices.size() || b >= mesh.vertices.size() || c >= mesh.vertices.size()
							|| mesh.vertices[a].normal[2] < 0.7f )
							continue;
						auto At = [&]( uint32_t v )
						{
							const float *p = mesh.vertices[v].position;
							return Vector( base.x + p[0], base.y + p[1], base.z + p[2] );
						};
						foliage::ScatterTriangle( At( a ), At( b ), At( c ), entry, line, [&]( const Vector &origin, float yaw, float scale )
						{
							if( plants.size() < MAX_PLANTS )
								plants.push_back( { origin, yaw, scale, reach, trunk } );
						} );
					}
				}
			}
		}
	}

	CFoliageSpacing spacing;
	for( size_t i = 0; i < placed; i++ )
		spacing.Add( plants[i].origin.x, plants[i].origin.y, plants[i].origin.z, plants[i].reach * plants[i].scale );
	std::stable_sort( plants.begin() + placed, plants.end(), foliage::PlacedBefore<plant_t> );
	for( size_t i = 0; i < plants.size(); i++ )
	{
		const plant_t &plant = plants[i];
		if( i >= placed && !spacing.Take( plant.origin.x, plant.origin.y, plant.origin.z, plant.reach * plant.scale ))
			continue;
		if( plant.trunk <= 0.0f )
			continue;
		g_cells[CellKey( (int)floor( plant.origin.x / TRUNK_CELL ), (int)floor( plant.origin.y / TRUNK_CELL ))].push_back( (int)g_trunks.size( ));
		g_trunks.push_back( { plant.origin, plant.trunk * plant.scale, TRUNK_HEIGHT * plant.scale, nullptr, 0 } );
	}

	if( !g_trunks.empty( ))
		ALERT( at_console, "foliage: %i solid trunks, first at %.0f %.0f %.0f\n", (int)g_trunks.size(),
			g_trunks[0].origin.x, g_trunks[0].origin.y, g_trunks[0].origin.z );
}

// before a shot is traced
void FoliageTrunks_Along( const Vector &start, const Vector &end )
{
	if( g_trunks.empty( ))
		return;

	// with the corners of the box
	TrunksOnLine( start, end, 1.414f, 0.0f, []( int num )
	{
		g_trunks[num].wanted = g_pass;
		MakeSolid( num );
	} );
}

void FoliageTrunks_Frame( void )
{
	if( g_trunks.empty() || gpGlobals->time < g_next )
		return;
	g_next = gpGlobals->time + 0.1f;
	g_pass++;

	// not while loading: the physics world is built after the plants
	if( !g_bodies )
	{
		g_bodies = true;
		for( const trunk_t &trunk : g_trunks )
			WorldPhysic->CreateStaticPillar( trunk.origin, trunk.radius, trunk.height );
	}

	std::vector<std::pair<float, int>> nearby;
	for( int i = 1; i < gpGlobals->maxEntities; i++ )
	{
		edict_t *edict = INDEXENT( i );
		if( !edict || edict->free )
			continue;
		if( !(( edict->v.flags & ( FL_CLIENT|FL_MONSTER )) && edict->v.health > 0 ) && !IsFlying( edict->v ))
			continue;
		const Vector at = edict->v.origin;
		const int cx = (int)floor( at.x / TRUNK_CELL ), cy = (int)floor( at.y / TRUNK_CELL );
		for( int x = cx - 1; x <= cx + 1; x++ )
		{
			for( int y = cy - 1; y <= cy + 1; y++ )
			{
				const auto cell = g_cells.find( CellKey( x, y ));
				if( cell == g_cells.end( ))
					continue;
				for( int num : cell->second )
				{
					trunk_t &trunk = g_trunks[num];
					const float distance = ( trunk.origin - at ).Length();
					if( trunk.wanted == g_pass || distance > TRUNK_REACH )
						continue;
					trunk.wanted = g_pass;
					nearby.push_back( { distance, num } );
				}
			}
		}
	}

	if( nearby.size() > MAX_TRUNKS )
	{
		std::nth_element( nearby.begin(), nearby.begin() + MAX_TRUNKS, nearby.end( ));
		for( size_t i = MAX_TRUNKS; i < nearby.size(); i++ )
			g_trunks[nearby[i].second].wanted = 0;
		nearby.resize( MAX_TRUNKS );
	}

	std::vector<int> old;
	old.swap( g_solid );
	for( int num : old )
	{
		trunk_t &trunk = g_trunks[num];
		if( trunk.wanted == g_pass )
			g_solid.push_back( num );
		else if( (CBaseEntity *)trunk.entity )
		{
			UTIL_Remove( trunk.entity );
			trunk.entity = nullptr;
		}
	}
	for( const auto &found : nearby )
		MakeSolid( found.second );
}

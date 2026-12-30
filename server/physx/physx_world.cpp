/*
physx_world.cpp - collision tree of the world and its cache files, split from physx_impl.cpp
Copyright (C) 2012 Uncle Mike
Copyright (C) 2022 SNMetamorph

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/

#ifdef USE_PHYSICS_ENGINE
#include <PxConfig.h>
#include "safe_string.h"
#include "physx_impl.h"
#include "saverestore.h"
#include "client.h"
#include "bspfile.h"
#include "triangleapi.h"
#include "studio.h"
#include "studio_collision.h"
#include "pm_defs.h"
#include "pm_movevars.h"
#include "animation.h"
#include "trace.h"
#include "game.h"
#include "build.h"
#include "error_stream.h"
#include "event_handler.h"
#include "holdable_item_controller.h"
#include "debug_renderer.h"
#include "contact_modify_callback.h"
#include "collision_filter_data.h"
#include "decomposed_shape.h"
#include "meshdesc_factory.h"
#include "crclib.h"
#include "enginecallback.h"
#include "worldformat/pxwm_c_api.h"
#include <PxMat33.h>
#include <PxMat44.h>
#include <vector>
#include <thread>
#include <fmt/format.h>

#include "profiler.h"

#if defined (HAS_PHYSIC_VEHICLE)
#include "NxVehicle.h"
#include "vehicles/NxParser.h"
#endif

#include "physx_local.h"

using namespace physx;


int CPhysicPhysX :: FLoadTree( char *szMapName )
{
	if( !szMapName || !*szMapName || !m_pPhysics )
		return 0;

	if( m_fLoaded )
	{
		if( !Q_stricmp( szMapName, m_szMapName ))
		{
			// stay on same map - no reload
			return 1;
		}

		if (m_pSceneActor)
			m_pSceneActor->release();
		m_pSceneActor = NULL;

		if (m_pSceneMesh)
			m_pSceneMesh->release();
		m_pSceneMesh = NULL;

		m_fLoaded = FALSE; // trying to load new collision tree 
	}

	// save off mapname
	Str_Copy(m_szMapName, szMapName);

	char szHullFilename[MAX_PATH];

	Q_snprintf( szHullFilename, sizeof( szHullFilename ), "cache/maps/%s.bin", szMapName );
	UserStream cacheFileStream(szHullFilename, true);
	m_pSceneMesh = m_pPhysics->createTriangleMesh(cacheFileStream);
	m_fWorldChanged = FALSE;

	return (m_pSceneMesh != NULL) ? TRUE : FALSE;
}

int CPhysicPhysX :: CheckBINFile( char *szMapName )
{
	if( !szMapName || !*szMapName || !m_pPhysics )
		return FALSE;

	// PXWM worlds need their entity meshes too, BuildPxwmCollisionTree has its own cache
	const model_t *world = (const model_t *)MODEL_HANDLE( 1 );
	if( world && world->type == mod_pxwm )
		return FALSE;

	char szBspFilename[MAX_PATH];
	char szHullFilename[MAX_PATH];

	Q_snprintf( szBspFilename, sizeof( szBspFilename ), "maps/%s.bsp", szMapName );
	Q_snprintf( szHullFilename, sizeof( szHullFilename ), "cache/maps/%s.bin", szMapName );

	BOOL retValue = TRUE;

	int iCompare;
	if ( COMPARE_FILE_TIME( szBspFilename, szHullFilename, &iCompare ))
	{
		if( iCompare > 0 )
		{
			// BSP file is newer.
			ALERT ( at_console, ".BIN file will be updated\n\n" );
			retValue = FALSE;
		}
	}
	else
	{
		retValue = FALSE;
	}

	return retValue;
}

void CPhysicPhysX::CacheNameForModel( model_t *model, fs::Path &hullfile, uint32_t hash, const char *suffix )
{
	if (!model->name || model->name[0] == '\0')
		return;

	std::string pathString = model->name;
    const size_t pos = pathString.find_first_of("/\\");
    if (pos != std::string::npos) {
        pathString.erase(0, pos + 1);
    }

	fs::Path modelPath{ pathString };
	std::string fileName = fmt::format("{}_{:08x}{}", modelPath.stem().string(), hash, suffix);
	hullfile = "cache" / modelPath.parent_path() / fileName;
}

uint32_t CPhysicPhysX::GetHashForModelState( model_t *model, int32_t body, int32_t skin )
{
	uint32_t hash;
	CRC32_Init(&hash);
	CRC32_ProcessBuffer(&hash, &body, sizeof(body));
	CRC32_ProcessBuffer(&hash, &skin, sizeof(skin));
	CRC32_ProcessBuffer(&hash, &model->modelCRC, sizeof(model->modelCRC));
	return CRC32_Final(hash);
}

//-----------------------------------------------------------------------------
// hulls - convex hulls cooked with NxCookingConvexMesh routine and stored into cache\*.hull
// meshes - triangle meshes cooked with NxCookingTriangleMesh routine and stored into cache\*.mesh
//-----------------------------------------------------------------------------
int CPhysicPhysX :: CheckFileTimes( const char *szFile1, const char *szFile2 )
{
	if( !szFile1 || !*szFile1 || !szFile2 || !*szFile2 )
		return FALSE;

	BOOL retValue = TRUE;

	int iCompare;
	if ( COMPARE_FILE_TIME( (char *)szFile1, (char *)szFile2, &iCompare ))
	{
		if( iCompare > 0 )
		{
			// MDL file is newer.
			retValue = FALSE;
		}
	}
	else
	{
		retValue = FALSE;
	}

	return retValue;
}

//-----------------------------------------------------------------------------
// assume m_pWorldModel is valid
//-----------------------------------------------------------------------------
int CPhysicPhysX :: ConvertEdgeToIndex( model_t *model, int edge )
{
	int e = model->surfedges[edge];
	return (e > 0) ? model->edges[e].v[0] : model->edges[-e].v[1];
}

// Cooked meshes of a PXWM world. The key is a hash of the geometry, so the file
// is still valid when only lights or entities of the map have changed.
struct pxwm_cook_header_t
{
	uint32_t	magic;
	uint32_t	version;
	uint64_t	hash;
	uint64_t	fileSize;	// a file that wasn't written completely is rejected
	uint32_t	meshCount;	// the first mesh is the world
	uint32_t	reserved;
};

struct pxwm_cook_mesh_t
{
	uint64_t	owner;		// 0 - world
	uint64_t	size;
};

constexpr uint32_t k_PxwmCookMagic = 0x4B435850; // PXCK
constexpr uint32_t k_PxwmCookVersion = 1;

static uint64_t HashPxwmGeometry( uint64_t hash, const void *data, size_t size )
{
	const uint8_t *bytes = static_cast<const uint8_t *>( data );
	hash = ( hash ^ size ) * 0x9E3779B97F4A7C15ull;
	for( size_t pos = 0; pos < size; pos += 8 )
	{
		uint64_t word = 0;
		memcpy( &word, bytes + pos, Q_min( size - pos, (size_t)8 ));
		hash = ( hash ^ word ) * 0x9E3779B97F4A7C15ull;
		hash ^= hash >> 32;
	}
	return hash;
}

int CPhysicPhysX :: BuildPxwmCollisionTree( model_t *model, char *szMapName )
{
	if( !m_pPhysics || !model )
		return FALSE;
	ClearPxwmOwnerMeshes();
	if( m_pSceneActor )
		m_pSceneActor->release();
	m_pSceneActor = NULL;
	if( m_pSceneMesh )
		m_pSceneMesh->release();
	m_pSceneMesh = NULL;

	int length = 0;
	char pxwm_path[MAX_QPATH];
	Q_strncpy( pxwm_path, model->name, sizeof( pxwm_path ));
	unsigned char *file = (unsigned char *)LOAD_FILE( pxwm_path, &length );
	if(( !file || length <= 0 ) && Q_strlen( pxwm_path ) > 4
		&& !Q_stricmp( pxwm_path + Q_strlen( pxwm_path ) - 4, ".bsp" ))
	{
		if( file ) FREE_FILE( file );
		Q_strncpy( pxwm_path + Q_strlen( pxwm_path ) - 4, ".pxwm", 6 );
		file = (unsigned char *)LOAD_FILE( pxwm_path, &length );
	}
	if( !file || length <= 0 )
	{
		ALERT( at_error, "BuildPxwmCollisionTree: unable to load %s\n", model->name );
		if( file ) FREE_FILE( file );
		return FALSE;
	}
	char error[256] = {};
	pxwm_world_t *world = pxwm_world_load_bytes( file, (size_t)length, error, sizeof( error ));
	FREE_FILE( file );
	if( !world )
	{
		ALERT( at_error, "BuildPxwmCollisionTree: %s\n", error );
		return FALSE;
	}

	// Map brush submodel names (*N) to PXWM owner entity ids so entity
	// collision can select the matching owner COLL shapes.
	const uint32_t entity_count = pxwm_world_entity_count( world );
	for( uint32_t e = 0; e < entity_count; ++e )
	{
		const char *model_value = pxwm_world_entity_value( world, e, "model" );
		if( !model_value || model_value[0] != '*' )
			continue;
		uint64_t owner_id = 0;
		if( !pxwm_world_entity_value( world, e, "classname" )
			|| !pxwm_world_entity_info( world, e, nullptr, nullptr, nullptr, nullptr, &owner_id ))
			continue;
		const int modelnum = atoi( model_value + 1 );
		if( modelnum > 0 )
			m_pxwmSubmodelToOwner[(uint64_t)modelnum] = owner_id;
	}

	struct OwnerMeshBuild
	{
		std::vector<PxVec3> points;
		std::vector<PxU32> indices;
	};
	std::map<uint64_t, OwnerMeshBuild> owner_meshes;
	std::vector<PxVec3> points;
	std::vector<PxU32> indices;
	const uint32_t shape_count = pxwm_world_collision_shape_count( world );
	for( uint32_t i = 0; i < shape_count; ++i )
	{
		pxwm_collision_shape_t shape{};
		if( !pxwm_world_collision_shape_info( world, i, &shape ))
			continue;
		if( shape.kind != 1u || shape.vertex_count == 0 || shape.index_count < 3 || !shape.vertices || !shape.indices )
			continue;
		double origin[3] = {};
		if( !pxwm_world_cell_origin( world, shape.cell_id, origin ))
		{
			ALERT( at_warning, "BuildPxwmCollisionTree: missing cell origin for %llu\n", (unsigned long long)shape.cell_id );
			continue;
		}
		OwnerMeshBuild *owner_build = shape.owner_id ? &owner_meshes[shape.owner_id] : nullptr;
		const PxU32 base = (PxU32)points.size();
		const PxU32 owner_base = owner_build ? (PxU32)owner_build->points.size() : 0;
		for( uint32_t v = 0; v < shape.vertex_count; ++v )
		{
			const PxVec3 p(
				float(origin[0] + double(shape.vertices[v * 3 + 0])),
				float(origin[1] + double(shape.vertices[v * 3 + 1])),
				float(origin[2] + double(shape.vertices[v * 3 + 2])) );
			if( !owner_build )
				points.push_back( p );
			else
				owner_build->points.push_back( p );
		}
		for( uint32_t k = 0; k < shape.index_count; ++k )
		{
			if( shape.indices[k] >= shape.vertex_count )
				continue;
			if( !owner_build )
				indices.push_back( base + shape.indices[k] );
			else
				owner_build->indices.push_back( owner_base + shape.indices[k] );
		}
	}
	pxwm_world_free( world );

	if( points.empty() || indices.size() < 3 )
	{
		ALERT( at_error, "BuildPxwmCollisionTree: no collision triangles for %s\n", model->name );
		return FALSE;
	}

	uint64_t hash = HashPxwmGeometry( PX_PHYSICS_VERSION, points.data(), points.size() * sizeof( PxVec3 ));
	hash = HashPxwmGeometry( hash, indices.data(), indices.size() * sizeof( PxU32 ));
	for( const auto &kv : owner_meshes )
	{
		hash = HashPxwmGeometry( hash, &kv.first, sizeof( kv.first ));
		hash = HashPxwmGeometry( hash, kv.second.points.data(), kv.second.points.size() * sizeof( PxVec3 ));
		hash = HashPxwmGeometry( hash, kv.second.indices.data(), kv.second.indices.size() * sizeof( PxU32 ));
	}

	char szHullFilename[MAX_PATH];
	Q_snprintf( szHullFilename, sizeof( szHullFilename ), "cache/maps/%s.pxwm.bin", szMapName );

	auto createMeshes = [&]( const std::vector<uint8_t> &data ) -> bool
	{
		pxwm_cook_header_t header;
		if( data.size() < sizeof( header ))
			return false;
		memcpy( &header, data.data(), sizeof( header ));
		if( header.magic != k_PxwmCookMagic || header.version != k_PxwmCookVersion || header.hash != hash || header.fileSize != data.size() )
			return false;

		size_t pos = sizeof( header );
		for( uint32_t i = 0; i < header.meshCount; i++ )
		{
			pxwm_cook_mesh_t mesh;
			if( data.size() - pos < sizeof( mesh ))
				return false;
			memcpy( &mesh, data.data() + pos, sizeof( mesh ));
			pos += sizeof( mesh );
			if( mesh.size > data.size() - pos )
				return false;

			MemoryReadBuffer input( data.data() + pos, (size_t)mesh.size );
			pos += (size_t)mesh.size;
			PxTriangleMesh *created = m_pPhysics->createTriangleMesh( input );
			if( !created )
				continue;
			if( mesh.owner )
				m_pxwmOwnerMeshes[mesh.owner] = created;
			else
				m_pSceneMesh = created;
		}
		return m_pSceneMesh != NULL;
	};

	std::vector<uint8_t> cooked;
	bool cached = fs::LoadFileToBuffer( szHullFilename, cooked ) && createMeshes( cooked );
	if( !cached && m_pCooking )
	{
		for( auto &kv : m_pxwmOwnerMeshes )
			kv.second->release();
		m_pxwmOwnerMeshes.clear();
		if( m_pSceneMesh )
			m_pSceneMesh->release();
		m_pSceneMesh = NULL;
		pxwm_cook_header_t header = { k_PxwmCookMagic, k_PxwmCookVersion, hash, 0, 0, 0 };
		cooked.assign( sizeof( header ), 0 );

		auto cook = [&]( uint64_t owner, const std::vector<PxVec3> &meshPoints, const std::vector<PxU32> &meshIndices )
		{
			if( meshPoints.empty() || meshIndices.size() < 3 )
				return;
			PxTriangleMeshDesc desc;
			desc.points.count = (PxU32)meshPoints.size();
			desc.points.data = meshPoints.data();
			desc.points.stride = sizeof( PxVec3 );
			desc.triangles.count = (PxU32)( meshIndices.size() / 3 );
			desc.triangles.data = meshIndices.data();
			desc.triangles.stride = 3 * sizeof( PxU32 );
			desc.flags = (PxMeshFlags)0;

			MemoryWriteBuffer output;
			if( !m_pCooking->cookTriangleMesh( desc, output ) || output.getSize() == 0 )
				return;
			const pxwm_cook_mesh_t mesh = { owner, output.getSize() };
			const uint8_t *meshBytes = reinterpret_cast<const uint8_t *>( &mesh );
			cooked.insert( cooked.end(), meshBytes, meshBytes + sizeof( mesh ));
			cooked.insert( cooked.end(), output.getData(), output.getData() + output.getSize() );
			header.meshCount++;
		};

		cook( 0, points, indices );
		for( const auto &kv : owner_meshes )
			cook( kv.first, kv.second.points, kv.second.indices );

		header.fileSize = cooked.size();
		memcpy( cooked.data(), &header, sizeof( header ));
		createMeshes( cooked );

		UserStream outputFileStream( szHullFilename, false );
		outputFileStream.write( cooked.data(), (uint32_t)cooked.size() );
	}
	m_fWorldChanged = TRUE;

	ALERT( at_console, "PXWM collision: %u triangles, %u vertices from %u shapes (%u entity owner meshes%s)\n",
		(unsigned)(indices.size() / 3), (unsigned)points.size(), (unsigned)shape_count,
		(unsigned)m_pxwmOwnerMeshes.size(), cached ? ", cached" : "" );
	return (m_pSceneMesh != NULL) ? TRUE : FALSE;
}

int CPhysicPhysX :: BuildCollisionTree( char *szMapName )
{
	if( !m_pPhysics )
		return FALSE;
	 
	// get a world struct
	if(( m_pWorldModel = (model_t *)MODEL_HANDLE( 1 )) == NULL )
	{
		ALERT( at_error, "BuildCollisionTree: unbale to fetch world pointer %s\n", szMapName );
		return FALSE;
	}

	if (m_pSceneActor)
		m_pSceneActor->release();
	m_pSceneActor = NULL;

	if (m_pSceneMesh)
		m_pSceneMesh->release();
	m_pSceneMesh = NULL;

	// save off mapname
	Str_Copy( m_szMapName, szMapName );

	if( m_pWorldModel->type == mod_pxwm )
		return BuildPxwmCollisionTree( m_pWorldModel, szMapName );

	ALERT( at_console, "Tree Collision out of Date. Rebuilding...\n" );

	// convert world from polygons to tri-list
	int i, numElems = 0, totalElems = 0;
	msurface_t *psurf;

	// compute vertexes count
	for( i = 0; i < m_pWorldModel->nummodelsurfaces; i++ )
	{
		psurf = &m_pWorldModel->surfaces[m_pWorldModel->firstmodelsurface + i];

		if( psurf->flags & ( SURF_DRAWTURB|SURF_DRAWSKY ))
			continue;

		totalElems += (psurf->numedges - 2);
	}

	PxU32 *indices = new PxU32[totalElems * 3];

	for( i = 0; i < m_pWorldModel->nummodelsurfaces; i++ )
	{
		psurf = &m_pWorldModel->surfaces[m_pWorldModel->firstmodelsurface + i];
		int k = psurf->firstedge;

		// don't create collision for water
		if( psurf->flags & ( SURF_DRAWTURB|SURF_DRAWSKY ))
			continue;

		for( int j = 0; j < psurf->numedges - 2; j++ )
		{
			indices[numElems*3+0] = ConvertEdgeToIndex( m_pWorldModel, k );
			indices[numElems*3+1] = ConvertEdgeToIndex( m_pWorldModel, k + j + 2 );
			indices[numElems*3+2] = ConvertEdgeToIndex( m_pWorldModel, k + j + 1 );
			numElems++;
		}
	}

	PX_ASSERT( totalElems == numElems );

	// build physical model
	PxTriangleMeshDesc levelDesc;
	levelDesc.points.count = m_pWorldModel->numvertexes;
	levelDesc.points.data = (const PxVec3*)&(m_pWorldModel->vertexes[0].position);
	levelDesc.points.stride = sizeof(mvertex_t);
	levelDesc.triangles.count = numElems;
	levelDesc.triangles.data = indices;
	levelDesc.triangles.stride = 3 * sizeof(PxU32);
	levelDesc.flags = (PxMeshFlags)0;

	char szHullFilename[MAX_PATH];
	Q_snprintf( szHullFilename, sizeof( szHullFilename ), "cache/maps/%s.bin", szMapName );

	if (m_pCooking)
	{
		UserStream outputFileStream(szHullFilename, false);
		bool status = m_pCooking->cookTriangleMesh(levelDesc, outputFileStream);
	}

	delete [] indices;

	UserStream inputFileStream(szHullFilename, true);
	m_pSceneMesh = m_pPhysics->createTriangleMesh(inputFileStream);
	m_fWorldChanged = TRUE;

	return (m_pSceneMesh != NULL) ? TRUE : FALSE;
}

#endif // USE_PHYSICS_ENGINE

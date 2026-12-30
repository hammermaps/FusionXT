/*
env_static.cpp - entity that represents static studiomodel geometry
Copyright (C) 2012 Uncle Mike

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/

#include "env_static.h"
#include "foliage_profiles.h"
#include "studio_collision.h"

LINK_ENTITY_TO_CLASS( env_static, CEnvStatic );
LINK_ENTITY_TO_CLASS( env_foliage, CEnvFoliage );

void CEnvFoliage :: Precache( void )
{
	PRECACHE_MODEL( GetModel() );
}

void CEnvFoliage :: Spawn( void )
{
	if( FStringNull( pev->model ))
	{
		REMOVE_ENTITY( edict() );
		return;
	}

	CBaseEntity *pOther = NULL;
	while(( pOther = UTIL_FindEntityByClassname( pOther, "env_foliage" )) != NULL )
	{
		if( pOther != this && !FStringNull( pOther->pev->model ) && FStrEq( pOther->GetModel(), GetModel() ))
		{
			REMOVE_ENTITY( edict() );
			return;
		}
	}

	Precache();
	pev->solid = SOLID_NOT;
	pev->movetype = MOVETYPE_NONE;
	SetBits( pev->effects, EF_NODRAW );
}

/*
================
UTIL_PrecacheFoliage

models that the renderer scatters over textures, see R_ScatterFoliage in gl_foliage.cpp
================
*/
static void ReadFoliageFile( CFoliageProfiles &profiles, const char *name )
{
	int length = 0;
	char *file = (char *)LOAD_FILE( name, &length );
	if( !file )
		return;
	config::ErrorList errors;	// the client reports them
	profiles.Parse( std::string_view( file, length ), name, errors );
	FREE_FILE( file );
}

void UTIL_PrecacheFoliage( void )
{
	CFoliageProfiles profiles;
	ReadFoliageFile( profiles, "scripts/foliage.json" );
	ReadFoliageFile( profiles, UTIL_VarArgs( "maps/%s_foliage.json", STRING( gpGlobals->mapname )));
	bool grows = !profiles.textures.empty();
	std::vector<std::string> models = profiles.Models();

	// the presets can be changed in the game, their models are needed, too
	std::vector<std::string> presets;
	if( g_physfuncs.pfnGetFilesList )
	{
		int count = 0;
		char **files = GET_FILES_LIST( "scripts/foliage/*.json", &count, 0 );
		presets.assign( files, files + count );	// loading a file may change the list
	}
	for( const std::string &name : presets )
	{
		CFoliageProfiles preset;	// the same profile names mean other plants in each one
		ReadFoliageFile( preset, name.c_str( ));
		grows = grows || !preset.textures.empty();
		for( const std::string &model : preset.Models( ))
			models.push_back( model );
	}

	// all of them, so that the profile can be changed in the game
	if( !grows )
		return;
	for( const std::string &model : models )
		PRECACHE_MODEL( STRING( ALLOC_STRING( model.c_str( ))));
	PRECACHE_MODEL( "sprites/null.spr" );	// of the solid trunks
}

void CEnvStatic :: Precache( void )
{
	PRECACHE_MODEL( GetModel() );
}

void CEnvStatic :: KeyValue( KeyValueData *pkvd )
{
	if( FStrEq(pkvd->szKeyName, "xform"))
	{
		UTIL_StringToVector( (float*)pev->startpos, pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "vlight_cache"))
	{
		m_iVertexLightCache = atoi( KeyNumber( pkvd ));
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "flight_cache"))
	{
		m_iSurfaceLightCache = atoi( KeyNumber( pkvd ));
		pkvd->fHandled = TRUE;
	}
	else BaseClass::KeyValue( pkvd );
}

void CEnvStatic :: Spawn( void )
{
	if( pev->startpos == g_vecZero )
		pev->startpos = Vector( pev->scale, pev->scale, pev->scale );

	if (m_iSurfaceLightCache)
	{
		SetBits(pev->iuser1, CF_STATIC_LIGHTMAPPED);
		pev->colormap = m_iSurfaceLightCache;
	}
	else
	{
		pev->colormap = m_iVertexLightCache;
	}

	// check xform values
	if( pev->startpos.x < 0.01f ) pev->startpos.x = 1.0f;
	if( pev->startpos.y < 0.01f ) pev->startpos.y = 1.0f;
	if( pev->startpos.z < 0.01f ) pev->startpos.z = 1.0f;
	if( pev->startpos.x > 16.0f ) pev->startpos.x = 16.0f;
	if( pev->startpos.y > 16.0f ) pev->startpos.y = 16.0f;
	if( pev->startpos.z > 16.0f ) pev->startpos.z = 16.0f;

	Precache();
	SET_MODEL( edict(), GetModel() );

	if( FBitSet( pev->spawnflags, SF_STATIC_SOLIDSHAPE ))
	{
		const studiohdr_t *phdr = (const studiohdr_t *)GET_MODEL_PTR( edict() );
		if( phdr && Studio_CollisionModel( phdr ))
			SetBits( pev->spawnflags, SF_STATIC_SOLID );
		else
			ALERT( at_console, "env_static: %s has no collision shape, it is not solid\n", GetModel( ));
	}

	// tell the client about static entity
	SetBits( pev->iuser1, CF_STATIC_ENTITY );

	if( FBitSet( pev->spawnflags, SF_STATIC_SOLID ))
	{
		if( WorldPhysic->Initialized( ))
			pev->solid = SOLID_CUSTOM;
		pev->movetype = MOVETYPE_NONE;
		AutoSetSize();
	}

	if( FBitSet( pev->spawnflags, SF_STATIC_DROPTOFLOOR ))
	{
		Vector origin = GetLocalOrigin();
		origin.z += 1;
		SetLocalOrigin( origin );
		UTIL_DropToFloor( this );
	}
	else
	{
		UTIL_SetOrigin( this, GetLocalOrigin( ));
	}

	if (FBitSet(pev->spawnflags, SF_STATIC_NODYNSHADOWS)) {
		SetBits(pev->effects, EF_NOSHADOW);
	}

	if( FBitSet( pev->spawnflags, SF_STATIC_SOLID ))
	{
		m_pUserData = WorldPhysic->CreateStaticBodyFromEntity( this );
		RelinkEntity( TRUE );
	}
	else
	{
		// remove from server
		MAKE_STATIC( edict() );
	}
}

void CEnvStatic :: SetObjectCollisionBox( void )
{
	// expand for rotation
	TransformAABB( EntityToWorldTransform(), pev->mins, pev->maxs, pev->absmin, pev->absmax );

	pev->absmin.x -= 1;
	pev->absmin.y -= 1;
	pev->absmin.z -= 1;
	pev->absmax.x += 1;
	pev->absmax.y += 1;
	pev->absmax.z += 1;
}

// automatically set collision box
void CEnvStatic :: AutoSetSize( void )
{
	studiohdr_t *pstudiohdr;
	pstudiohdr = (studiohdr_t *)GET_MODEL_PTR( edict() );

	if( pstudiohdr == NULL )
	{
		UTIL_SetSize( pev, Vector( -10, -10, -10 ), Vector( 10, 10, 10 ));
		ALERT( at_error, "env_model: unable to fetch model pointer!\n" );
		return;
	}

	mstudioseqdesc_t *pseqdesc = (mstudioseqdesc_t *)((byte *)pstudiohdr + pstudiohdr->seqindex);
	UTIL_SetSize( pev, pseqdesc[pev->sequence].bbmin * pev->startpos, pseqdesc[pev->sequence].bbmax * pev->startpos );
}

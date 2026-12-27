/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/
#pragma once
#include <PxPhysicsAPI.h>

// PhysX cooks with free functions, this holds the parameters for them
class CCooking
{
public:
	explicit CCooking( const physx::PxCookingParams &params ) : m_params( params ) {}

	bool cookConvexMesh( const physx::PxConvexMeshDesc &desc, physx::PxOutputStream &stream ) const
	{
		return PxCookConvexMesh( m_params, desc, stream );
	}

	bool cookTriangleMesh( const physx::PxTriangleMeshDesc &desc, physx::PxOutputStream &stream ) const
	{
		return PxCookTriangleMesh( m_params, desc, stream );
	}

	bool validateTriangleMesh( const physx::PxTriangleMeshDesc &desc ) const
	{
		return PxValidateTriangleMesh( m_params, desc );
	}

	void release() { delete this; }

private:
	physx::PxCookingParams m_params;
};

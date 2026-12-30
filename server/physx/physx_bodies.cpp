/*
physx_bodies.cpp - creating, saving and restoring of bodies, split from physx_impl.cpp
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


void *CPhysicPhysX :: CreateBodyFromEntity( CBaseEntity *pObject )
{
	PxConvexMesh *pCollision = ConvexMeshFromEntity(pObject);
	if (!pCollision)
		return NULL;

	PxRigidDynamic *pActor = m_pPhysics->createRigidDynamic(PxTransform(PxIdentity));
	PxMeshScale scale(pObject->GetScale());
	PxShape *pShape = PxRigidActorExt::createExclusiveShape(*pActor, PxConvexMeshGeometry(pCollision, scale), *m_pDefaultMaterial);

	if (!pActor)
	{
		ALERT(at_error, "failed to create rigidbody from entity %s\n", pObject->GetClassname());
		return NULL;
	}

	float mat[16];
	float maxVelocity = CVAR_GET_FLOAT("sv_maxvelocity");
	matrix4x4(pObject->GetAbsOrigin(), pObject->GetAbsAngles(), 1.0f).CopyToArray(mat);
	PxTransform pose = PxTransform(PxMat44(mat));

	pActor->setGlobalPose(pose);
	pActor->setName(pObject->GetClassname());
	pActor->setSolverIterationCounts(k_SolverIterationCount);
	pActor->setRigidBodyFlag(PxRigidBodyFlag::eENABLE_CCD, true);
	pActor->setLinearVelocity(pObject->GetLocalVelocity());
	pActor->setAngularVelocity(pObject->GetLocalAvelocity());
	pActor->setMaxLinearVelocity(maxVelocity);
	pActor->setMaxAngularVelocity(720.0);
	pActor->userData = pObject->edict();

	float density = pObject->GetDensity();
	if (density <= 0.0f)
		density = k_DefaultDensity;

	PxRigidBodyExt::updateMassAndInertia(*pActor, density);

	m_pScene->addActor(*pActor);
	pObject->m_iActorType = ACTOR_DYNAMIC;
	pObject->m_pUserData = pActor;
	return pActor;
}

void *CPhysicPhysX :: CreateSphereBody( CBaseEntity *pObject, float radius, float restitution, bool projectile )
{
	if( !m_pScene || radius <= 0.0f )
		return NULL;

	// the shape keeps its own reference to the material
	PxMaterial *pMaterial = m_pPhysics->createMaterial( 0.8f, 0.7f, restitution );
	if( projectile )
		pMaterial->setRestitutionCombineMode( PxCombineMode::eMAX );	// the world has none of its own
	PxRigidDynamic *pActor = m_pPhysics->createRigidDynamic( PxTransform( PxVec3( pObject->GetAbsOrigin( ))));
	PxShape *pShape = pActor ? PxRigidActorExt::createExclusiveShape( *pActor, PxSphereGeometry( radius ), *pMaterial ) : nullptr;
	pMaterial->release();

	if( !pShape )
	{
		ALERT( at_error, "failed to create a ball for entity %s\n", pObject->GetClassname( ));
		if( pActor ) pActor->release();
		return NULL;
	}

	CollisionFilterData filterData;
	filterData.SetDebrisFlag( true );
	filterData.SetProjectileFlag( projectile );
	pShape->setSimulationFilterData( filterData.ToNativeType( ));

	PxRigidBodyExt::updateMassAndInertia( *pActor, k_DefaultDensity );
	pActor->setName( pObject->GetClassname( ));
	pActor->setLinearVelocity( pObject->GetLocalVelocity( ));
	pActor->setMaxLinearVelocity( CVAR_GET_FLOAT( "sv_maxvelocity" ));
	pActor->setMaxDepenetrationVelocity( 100.0f );
	pActor->setMaxAngularVelocity( 40.0f );
	pActor->setAngularDamping( projectile ? 2.0f : 0.2f );	// a grenade soon stops rolling
	pActor->setAngularVelocity( pObject->GetLocalAvelocity( ));
	pActor->setRigidBodyFlag( PxRigidBodyFlag::eENABLE_CCD, true );
	pActor->userData = pObject->edict();

	m_pScene->addActor( *pActor );
	pObject->m_iActorType = ACTOR_DYNAMIC;
	pObject->m_pUserData = pActor;
	return pActor;
}

/*
=================
CreateBoxFromEntity

used for characters: clients and monsters
=================
*/
void *CPhysicPhysX :: CreateBoxFromEntity( CBaseEntity *pObject )
{
	PxBoxGeometry boxGeometry;
	boxGeometry.halfExtents = pObject->pev->size * k_PaddingFactor;

	// Some decorative monsters (e.g. monster_furniture with a broken/empty
	// studio model bounds) have a zero entity size; PhysX rejects a zero
	// box geometry, so skip their physics shadow instead of spamming errors.
	if( boxGeometry.halfExtents.x <= 0.0f || boxGeometry.halfExtents.y <= 0.0f || boxGeometry.halfExtents.z <= 0.0f )
	{
		ALERT( at_warning, "PhysX: skipping zero-size box for entity %s (size %.2f %.2f %.2f)\n",
			pObject->GetClassname(), pObject->pev->size.x, pObject->pev->size.y, pObject->pev->size.z );
		return NULL;
	}

	PxRigidDynamic *pActor = m_pPhysics->createRigidDynamic(PxTransform(PxIdentity));
	PxShape *pShape = PxRigidActorExt::createExclusiveShape(*pActor, boxGeometry, *m_pDefaultMaterial);

	if (!pActor || !pShape)
	{
		ALERT( at_error, "failed to create rigidbody from entity %s (box size %.2f %.2f %.2f)\n",
			pObject->GetClassname(), pObject->pev->size.x, pObject->pev->size.y, pObject->pev->size.z );
		if( pActor ) pActor->release();
		return NULL;
	}

	CollisionFilterData filterData;
	filterData.SetCharacterFlag( true );
	filterData.SetMonsterFlag( FBitSet( pObject->pev->flags, FL_MONSTER ) && !pObject->IsPlayer( ));
	pShape->setSimulationFilterData( filterData.ToNativeType( ));

	Vector origin = (pObject->IsMonster()) ? Vector( 0, 0, pObject->pev->maxs.z / 2.0f ) : g_vecZero;
	origin += pObject->GetAbsOrigin();
	PxTransform pose = PxTransform(origin);

	pActor->setName(pObject->GetClassname());
	pActor->setGlobalPose(pose);
	pActor->setRigidBodyFlag(PxRigidBodyFlag::eKINEMATIC, true);
	pActor->userData = pObject->edict();
	m_pScene->addActor(*pActor);

	pObject->m_iActorType = ACTOR_CHARACTER;
	pObject->m_pUserData = pActor;

	return pActor;
}

void *CPhysicPhysX::CreateKinematicBodyFromEntity(CBaseEntity *pObject)
{
	PxTriangleMesh *pCollision = TriangleMeshFromEntity(pObject);
	if (!pCollision)
		return NULL;

	PxRigidDynamic *pActor = m_pPhysics->createRigidDynamic(PxTransform(PxIdentity));
	if (!pActor)
	{
		ALERT(at_error, "failed to create kinematic from entity %s\n", pObject->GetClassname());
		return NULL;
	}

	if (!UTIL_CanRotate(pObject))
	{
		// entity missed origin-brush
		pActor->setRigidDynamicLockFlags(
			PxRigidDynamicLockFlag::eLOCK_ANGULAR_X |
			PxRigidDynamicLockFlag::eLOCK_ANGULAR_Y |
			PxRigidDynamicLockFlag::eLOCK_ANGULAR_Z);
	}

	float mat[16];
	matrix4x4(pObject->GetAbsOrigin(), pObject->GetAbsAngles(), 1.0f).CopyToArray(mat);

	PxTransform pose = PxTransform(PxMat44(mat));
	pActor->setName(pObject->GetClassname());
	pActor->setGlobalPose(pose);
	pActor->setSolverIterationCounts(k_SolverIterationCount);
	pActor->setRigidBodyFlag(PxRigidBodyFlag::eKINEMATIC, true);
	pActor->userData = pObject->edict();

	PxMeshScale scale(pObject->GetScale());
	PxShape *pShape = PxRigidActorExt::createExclusiveShape(*pActor, PxTriangleMeshGeometry(pCollision, scale), *m_pDefaultMaterial);
	if( !pShape )
	{
		ALERT( at_error, "failed to create kinematic shape from entity %s (scale %.2f %.2f %.2f)\n",
			pObject->GetClassname(), scale.scale.x, scale.scale.y, scale.scale.z );
		pActor->release();
		return NULL;
	}
	m_pScene->addActor(*pActor);
	pObject->m_iActorType = ACTOR_KINEMATIC;
	pObject->m_pUserData = pActor;
	return pActor;
}

void CPhysicPhysX :: CreateStaticPillar( const Vector &base, float radius, float height )
{
	if( !m_pScene )
		return;

	const PxTransform pose( PxVec3( base.x, base.y, base.z + height * 0.5f ));
	PxRigidStatic *pActor = m_pPhysics->createRigidStatic( pose );
	if( !pActor )
		return;
	PxRigidActorExt::createExclusiveShape( *pActor, PxBoxGeometry( radius, radius, height * 0.5f ), *m_pDefaultMaterial );
	m_pScene->addActor( *pActor );
}

void *CPhysicPhysX :: CreateStaticBodyFromEntity( CBaseEntity *pObject )
{
	PxTriangleMesh *pCollision = TriangleMeshFromEntity( pObject );
	if( !pCollision ) 
		return NULL;

	float mat[16];
	matrix4x4(pObject->GetAbsOrigin(), pObject->GetAbsAngles(), 1.0f).CopyToArray(mat);

	bool conveyorEntity = FBitSet(pObject->pev->flags, FL_CONVEYOR);
	PxTransform pose = PxTransform(PxMat44(mat));
	PxMeshScale scale(pObject->GetScale());
	PxMaterial *material = conveyorEntity ? m_pConveyorMaterial : m_pDefaultMaterial;
	PxRigidStatic *pActor = m_pPhysics->createRigidStatic(pose);
	PxShape *pShape = PxRigidActorExt::createExclusiveShape(*pActor, PxTriangleMeshGeometry(pCollision, scale), *material);

	if( !pActor || !pShape )
	{
		ALERT( at_error, "failed to create static from entity %s (scale %.2f %.2f %.2f)\n",
			pObject->GetClassname( ), scale.scale.x, scale.scale.y, scale.scale.z );
		if( pActor ) pActor->release();
		return NULL;
	}

	if (conveyorEntity) 
	{
		CollisionFilterData filterData;
		filterData.SetConveyorFlag(true);
		pShape->setSimulationFilterData(filterData.ToNativeType());
	}

	pActor->setName( pObject->GetClassname( ));
	pActor->userData = pObject->edict();
	m_pScene->addActor(*pActor);

	pObject->m_iActorType = ACTOR_STATIC;
	pObject->m_pUserData = pActor;

	return pActor;
}

// The actor has the origin of the entity, so the box needs an offset to its center.
PxShape *CPhysicPhysX::CreateTriggerShape(PxRigidActor *pActor, CBaseEntity *pEntity)
{
	Vector center = pEntity->pev->mins + pEntity->pev->size / 2.0f;
	PxBoxGeometry box;
	box.halfExtents = pEntity->pev->size / 2.0f;

	PxShape *pShape = PxRigidActorExt::createExclusiveShape(*pActor, box, *m_pDefaultMaterial);
	if (pShape)
	{
		pShape->setLocalPose(PxTransform(center));
		pShape->setFlag(PxShapeFlag::eSIMULATION_SHAPE, false);
		pShape->setFlag(PxShapeFlag::eTRIGGER_SHAPE, true);
	}
	return pShape;
}

void *CPhysicPhysX::CreateTriggerFromEntity(CBaseEntity *pEntity)
{
	matrix4x4 m(pEntity->GetAbsOrigin(), pEntity->GetAbsAngles(), 1.0f);
	PxRigidDynamic *pActor = m_pPhysics->createRigidDynamic(PxTransform(PxMat44(m)));
	PxShape *pShape = pActor ? CreateTriggerShape(pActor, pEntity) : nullptr;

	if (!pActor || !pShape)
	{
		ALERT( at_error, "failed to create trigger actor from entity %s (box size %.2f %.2f %.2f)\n",
			pEntity->GetClassname(), pEntity->pev->size.x, pEntity->pev->size.y, pEntity->pev->size.z );
		if( pActor ) pActor->release();
		return NULL;
	}

	// moved together with the entity by MoveKinematic
	pActor->setRigidBodyFlag(PxRigidBodyFlag::eKINEMATIC, true);
	pActor->setActorFlag(PxActorFlag::eDISABLE_GRAVITY, true);
	pActor->setName(pEntity->GetClassname());
	pActor->userData = pEntity->edict();
	m_pScene->addActor(*pActor);

	pEntity->m_iActorType = ACTOR_TRIGGER;
	pEntity->m_pUserData = pActor;

	return pActor;
}

/*
===============

PHYSICS SAVE\RESTORE SYSTEM

===============
*/

// list of variables that needs to be saved	how it will be saved

/*
// actor description
NxMat34		globalPose;		pev->origin, pev->angles 
const NxBodyDesc*	body;			not needs
NxReal		density;			constant (???)
NxU32		flags;			m_iActorFlags;
NxActorGroup	group;			pev->groupinfo (???).
NxU32		contactReportFlags; 	not needs (already set by scene rules)
NxU16		forceFieldMaterial;		not needs (not used)
void*		userData;			not needs (automatically restored)
const char*	name;			not needs (automatically restored)
NxCompartment	*compartment;		not needs (not used)
NxActorDescType	type;			not needs (automatically restored) 
// body description
NxMat34		massLocalPose;		not needs (probably automatically recomputed on apply shape)
NxVec3		massSpaceInertia;		not needs (probably automatically recomputed on apply shape)
NxReal		mass;			not needs (probably automatically recomputed on apply shape)
NxVec3		linearVelocity;		pev->velocity
NxVec3		angularVelocity;		pev->avelocity
NxReal		wakeUpCounter;		not needs (use default)
NxReal		linearDamping;		not needs (use default)
NxReal		angularDamping;		not needs (use default)
NxReal		maxAngularVelocity; 	not needs (already set by scene rules)
NxReal		CCDMotionThreshold;		not needs (use default)
NxU32		flags;			m_iBodyFlags;
NxReal		sleepLinearVelocity; 	not needs (already set by scene rules)
NxReal		sleepAngularVelocity; 	not needs (already set by scene rules)
NxU32		solverIterationCount;	not needs (use default)
NxReal		sleepEnergyThreshold;	not needs (use default)
NxReal		sleepDamping;		not needs (use default)
NxReal		contactReportThreshold;	not needs (use default)
*/

/*
===============
SaveBody

collect all the info from generic actor
===============
*/
void CPhysicPhysX :: SaveBody( CBaseEntity *pEntity )
{
	PxActor *pActor = ActorFromEntity(pEntity);
	if (!pActor)
	{
		ALERT(at_warning, "SaveBody: physic entity %i missed actor!\n", pEntity->m_iActorType);
		return;
	}

	PxRigidActor *pRigidActor = pActor->is<PxRigidActor>();
	if (!pRigidActor)
	{
		ALERT(at_warning, "SaveBody: physic entity %i missed rigid actor!\n", pEntity->m_iActorType);
		return;
	}

	PxShape *shape;
	PxFilterData filterData;
	PxRigidDynamic *pRigidBody = pRigidActor->is<PxRigidDynamic>();

	if (pRigidActor->getShapes(&shape, 1)) {
		filterData = shape->getSimulationFilterData();
	}

	// filter data get and stored only for one shape, but it can be more than one
	// assumed that all attached shapes have same filter data
	pEntity->m_iFilterData[0] = filterData.word0;
	pEntity->m_iFilterData[1] = filterData.word1;
	pEntity->m_iFilterData[2] = filterData.word2;
	pEntity->m_iFilterData[3] = filterData.word3;

	pEntity->m_iActorFlags = pRigidActor->getActorFlags();
	if (pRigidBody) {
		pEntity->m_iBodyFlags = pRigidBody->getRigidBodyFlags();
		pEntity->m_flBodyMass = pRigidBody->getMass();
		pEntity->m_fFreezed = pRigidBody->isSleeping();
	}
	else {
		pEntity->m_iBodyFlags = 0;
		pEntity->m_flBodyMass = 0.0f;
		pEntity->m_fFreezed = false;
	}

	if (pEntity->m_iActorType == ACTOR_DYNAMIC)
	{
		// update movement variables
		UpdateEntityTransform(pEntity);
	}
}

/*
===============
RestoreBody

re-create shape, apply physic params
===============
*/						
void *CPhysicPhysX :: RestoreBody( CBaseEntity *pEntity )
{
	// physics not initialized?
	if (!m_pScene)
		return NULL;

	// the world body belongs to the map and is made by SetupWorld
	if (pEntity->edict() == INDEXENT(0))
		return m_pSceneActor;

	// the shadow of a player or monster is built from the entity: without a body at the time of
	// saving there are no values to restore, and a body that isn't kinematic crashes when moved
	if (pEntity->m_iActorType == ACTOR_CHARACTER)
		return CreateBoxFromEntity(pEntity);

	PxShape *pShape;
	PxRigidActor *pActor;
	PxTransform pose;
	Vector angles = pEntity->GetAbsAngles();
	PxMeshScale scale(pEntity->GetScale());

	if (pEntity->m_iActorType == ACTOR_CHARACTER) {
		angles = g_vecZero;	// no angles for NPC and client
	}

	float mat[16];
	matrix4x4 m(pEntity->GetAbsOrigin(), angles, 1.0f);
	m.CopyToArray(mat);
	pose = PxTransform(PxMat44(mat));

	if (pEntity->m_iActorType == ACTOR_STATIC) {
		pActor = m_pPhysics->createRigidStatic(pose);
	}
	else {
		pActor = m_pPhysics->createRigidDynamic(pose);
	}

	if (!pActor)
	{
		ALERT(at_error, "RestoreBody: unbale to create actor with type (%i)\n", pEntity->m_iActorType);
		return NULL;
	}

	PxRigidDynamic *pRigidBody = pActor->is<PxRigidDynamic>();
	if (pEntity->m_iActorType == ACTOR_KINEMATIC || pEntity->m_iActorType == ACTOR_TRIGGER)
	{
		// set kinematic flag before shape creating, this is required by design
		pRigidBody->setRigidBodyFlag(PxRigidBodyFlag::eKINEMATIC, true);
	}

	switch (pEntity->m_iActorType)
	{
		case ACTOR_DYNAMIC:
		{
			PxConvexMesh *convexMesh = ConvexMeshFromEntity(pEntity);
			if (!convexMesh) {
				ALERT(at_error, "RestoreBody: failed to create convex mesh\n");
				pActor->release();
				return NULL;
			}

			pShape = PxRigidActorExt::createExclusiveShape(*pActor, PxConvexMeshGeometry(convexMesh, scale), *m_pDefaultMaterial);
			break;
		}
		case ACTOR_CHARACTER:
		{
			PxBoxGeometry box;
			box.halfExtents = pEntity->pev->size * k_PaddingFactor;
			pShape = PxRigidActorExt::createExclusiveShape(*pActor, box, *m_pDefaultMaterial);
			break;
		}
		case ACTOR_KINEMATIC:
		case ACTOR_STATIC:
		{
			PxTriangleMesh *triangleMesh = TriangleMeshFromEntity(pEntity);
			if (!triangleMesh) {
				ALERT(at_error, "RestoreBody: failed to create triangle mesh\n");
				pActor->release();
				return NULL;
			}

			PxMaterial *pMaterial = m_pDefaultMaterial;
			if (pEntity->pev->flags & FL_CONVEYOR) {
				pMaterial = m_pConveyorMaterial;
			}
			pShape = PxRigidActorExt::createExclusiveShape(*pActor, PxTriangleMeshGeometry(triangleMesh, scale), *pMaterial);
			break;
		}
		case ACTOR_TRIGGER:
		{
			pShape = CreateTriggerShape(pActor, pEntity);
			break;
		}
		default:
		{
			ALERT(at_error, "RestoreBody: invalid actor type %i\n", pEntity->m_iActorType);
			pActor->release();
			return NULL;
		}
	}

	if (!pShape) {
		ALERT(at_error, "RestoreBody: failed to create shape\n");
		pActor->release();
		return NULL;
	}

	PxFilterData filterData;
	filterData.word0 = pEntity->m_iFilterData[0];
	filterData.word1 = pEntity->m_iFilterData[1];
	filterData.word2 = pEntity->m_iFilterData[2];
	filterData.word3 = pEntity->m_iFilterData[3];
	pShape->setSimulationFilterData(filterData);

	// fill in actor description
	if (pEntity->m_iActorType == ACTOR_KINEMATIC || pEntity->m_iActorType == ACTOR_TRIGGER)
	{
		// moved by the game only, triangle meshes have no mass
		pRigidBody->setRigidBodyFlags(static_cast<PxRigidBodyFlags>(pEntity->m_iBodyFlags));
		pRigidBody->setRigidBodyFlag(PxRigidBodyFlag::eKINEMATIC, true);
	}
	else if (pEntity->m_iActorType != ACTOR_STATIC)
	{
		pRigidBody->setRigidBodyFlags(static_cast<PxRigidBodyFlags>(pEntity->m_iBodyFlags));
		pRigidBody->setMass(pEntity->m_flBodyMass);
		pRigidBody->setSolverIterationCounts(k_SolverIterationCount);

		if (!(pRigidBody->getRigidBodyFlags() & PxRigidBodyFlag::eKINEMATIC))
		{
			pRigidBody->setLinearVelocity(pEntity->GetAbsVelocity());
			pRigidBody->setAngularVelocity(pEntity->GetAbsAvelocity());
		}

		float density = pEntity->GetDensity();
		if (density <= 0.0f)
			density = k_DefaultDensity;

		PxRigidBodyExt::updateMassAndInertia(*pRigidBody, density);
	}

	pActor->userData = pEntity->edict();
	pActor->setActorFlags(static_cast<PxActorFlags>(pEntity->m_iActorFlags));
	pActor->setName(pEntity->GetClassname());
	pEntity->m_pUserData = pActor;
	m_pScene->addActor(*pActor);

	// a body can only sleep when it's part of the scene
	if (pEntity->m_fFreezed && pEntity->m_iActorType == ACTOR_DYNAMIC && !(pRigidBody->getRigidBodyFlags() & PxRigidBodyFlag::eKINEMATIC)) {
		pRigidBody->putToSleep();
	}
	return pActor;
}

#endif // USE_PHYSICS_ENGINE

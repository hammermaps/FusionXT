/*
physx_impl.cpp - part of PhysX physics engine implementation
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

// Runs the tasks of small simulation steps on the calling thread. Most maps have only
// a few awake bodies, waking up a worker and waiting for it takes longer than that.
// Kinematic bodies (doors, fans) are not solved and don't count.
class AdaptiveCpuDispatcher : public PxCpuDispatcher
{
public:
	explicit AdaptiveCpuDispatcher( PxCpuDispatcher *pWorkers ) : m_pWorkers( pWorkers ) {}

	// must not be called while a step is running
	void SetActiveBodies( PxU32 count ) { m_bInline = count < k_MinBodiesForWorkers; }

	void submitTask( PxBaseTask &task ) override
	{
		if( m_bInline )
		{
			task.run();
			task.release();
		}
		else m_pWorkers->submitTask( task );
	}

	PxU32 getWorkerCount() const override { return m_pWorkers->getWorkerCount(); }

private:
	static constexpr PxU32 k_MinBodiesForWorkers = 64;

	PxCpuDispatcher *m_pWorkers;
	bool m_bInline = false;
};

CPhysicPhysX	g_physicPhysX;
IPhysicLayer	*WorldPhysic = &g_physicPhysX;

// The setting comes from the command line or a config file, both are read after the game has started.
void Physic_ApplyAllowSetting( void )
{
	if( g_allow_physx != NULL && g_allow_physx->value == 0.0f )
	{
		if( WorldPhysic == &g_physicPhysX )
			ALERT( at_console, "PhysX is off for this map (sv_allow_PhysX 0)\n" );
		GameInitNullPhysics();
		return;
	}

	WorldPhysic = &g_physicPhysX;
	if( !g_physicPhysX.Initialized( ))
		g_physicPhysX.InitPhysic();
}

void Physic_Shutdown( void )
{
	g_physicPhysX.FreePhysic();	// also if it is switched off at the moment
}

CPhysicPhysX::CPhysicPhysX() : 
	m_pPhysics(nullptr),
	m_pFoundation(nullptr),
	m_pDispatcher(nullptr),
	m_pScene(nullptr),
	m_pWorldModel(nullptr),
	m_pSceneMesh(nullptr),
	m_pSceneActor(nullptr),
	m_pDefaultMaterial(nullptr),
	m_pConveyorMaterial(nullptr),
	m_pCooking(nullptr),
	m_pVisualDebugger(nullptr),
	m_fLoaded(false),
	m_fDisableWarning(false),
	m_fWorldChanged(false),
	m_traceStateChanges(false),
	m_flAccumulator(0.0)
{
	m_szMapName[0] = '\0';
	p_speeds_msg[0] = '\0';
	m_worldBounds.minimum = PxVec3(-32768, -32768, -32768);
	m_worldBounds.maximum = PxVec3(32768, 32768, 32768);
}

void CPhysicPhysX :: InitPhysic( void )
{
	if( m_pPhysics )
	{
		ALERT( at_error, "InitPhysic: physics already initalized\n" );
		return;
	}

	if( g_allow_physx != NULL && g_allow_physx->value == 0.0f )
	{
		ALERT( at_console, "InitPhysic: PhysX support is disabled by user.\n" );
		GameInitNullPhysics ();
		return;
	}

	m_pFoundation = PxCreateFoundation(PX_PHYSICS_VERSION, m_Allocator, m_errorCallback);
	if (!m_pFoundation)
	{
		ALERT(at_error, "InitPhysic: failed to create foundation\n");
		GameInitNullPhysics();
		return;
	}

	PxTolerancesScale scale;
	scale.length = 1.0f / METERS_PER_INCH;   // typical length of an object
	scale.speed = 800.0;   // typical speed of an object, gravity*1s is a reasonable choice
	
	if (DebugEnabled()) 
	{
		m_pVisualDebugger = PxCreatePvd(*m_pFoundation);
		PxPvdTransport *transport = PxDefaultPvdSocketTransportCreate("127.0.0.1", 5425, 300);
		m_pVisualDebugger->connect(*transport, PxPvdInstrumentationFlag::eALL);
	}

	m_pPhysics = PxCreatePhysics(PX_PHYSICS_VERSION, *m_pFoundation, scale, false, m_pVisualDebugger);
	m_pDispatcher = PxDefaultCpuDispatcherCreate(std::thread::hardware_concurrency());
	if (!m_pPhysics)
	{
		ALERT( at_error, "InitPhysic: failed to initalize physics engine\n" );
		GameInitNullPhysics();
		return;
	}

	m_pCooking = new CCooking(PxCookingParams(scale));
	if (!m_pCooking)
	{
		ALERT( at_warning, "InitPhysic: failed to initalize cooking library\n" );
	}

	if (!PxInitExtensions(*m_pPhysics, m_pVisualDebugger)) {
		ALERT( at_warning, "InitPhysic: failed to initalize extensions\n" );
	}

	// create objects needed for scene creation
	m_debugRenderer = std::make_unique<DebugRenderer>();
	m_eventHandler = std::make_unique<EventHandler>();
	m_contactModifyCallback = std::make_unique<ContactModifyCallback>();
	m_holdableController = std::make_unique<HoldableItemController>();

	// create a scene
	PxSceneDesc sceneDesc(scale);
	sceneDesc.simulationEventCallback = m_eventHandler.get();
	sceneDesc.contactModifyCallback = m_contactModifyCallback.get();
	sceneDesc.gravity = PxVec3(0.0f, 0.0f, -800.0f);
	sceneDesc.flags = PxSceneFlag::eENABLE_CCD;
	m_adaptiveDispatcher = std::make_unique<AdaptiveCpuDispatcher>(m_pDispatcher);
	sceneDesc.cpuDispatcher = m_adaptiveDispatcher.get();
	sceneDesc.sanityBounds = m_worldBounds;
	sceneDesc.filterShader = [](
		PxFilterObjectAttributes attributes0, PxFilterData filterData0,
		PxFilterObjectAttributes attributes1, PxFilterData filterData1,
		PxPairFlags& pairFlags, const void* constantBlock, PxU32 constantBlockSize) -> PxFilterFlags {
			// a vehicle passes triggers and characters: the game moves them out of its way
			const CollisionFilterData first(filterData0);
			const CollisionFilterData second(filterData1);
			if (first.HasVehicleFlag() || second.HasVehicleFlag())
			{
				if (first.HasCharacterFlag() || second.HasCharacterFlag()
					|| PxFilterObjectIsTrigger(attributes0) || PxFilterObjectIsTrigger(attributes1))
					return PxFilterFlag::eSUPPRESS;

				pairFlags = PxPairFlag::eCONTACT_DEFAULT | PxPairFlag::eDETECT_CCD_CONTACT;
				return PxFilterFlag::eDEFAULT;
			}

			// ropes pass triggers, characters and each other
			if (first.HasRopeFlag() || second.HasRopeFlag())
			{
				if (first.HasRopeFlag() == second.HasRopeFlag() || first.HasCharacterFlag() || second.HasCharacterFlag()
					|| PxFilterObjectIsTrigger(attributes0) || PxFilterObjectIsTrigger(attributes1))
					return PxFilterFlag::eSUPPRESS;

				pairFlags = PxPairFlag::eCONTACT_DEFAULT | PxPairFlag::eDETECT_CCD_CONTACT;
				return PxFilterFlag::eDEFAULT;
			}

		    if (PxFilterObjectIsTrigger(attributes0) || PxFilterObjectIsTrigger(attributes1))
			{
				pairFlags = PxPairFlag::eTRIGGER_DEFAULT;
				return PxFilterFlag::eDEFAULT;
			}

			pairFlags = PxPairFlag::eCONTACT_DEFAULT
					  | PxPairFlag::eDETECT_CCD_CONTACT
					  | PxPairFlag::eNOTIFY_TOUCH_CCD
					  |	PxPairFlag::eNOTIFY_TOUCH_FOUND
					  |	PxPairFlag::eNOTIFY_TOUCH_PERSISTS
					  | PxPairFlag::eNOTIFY_CONTACT_POINTS
					  | PxPairFlag::eCONTACT_EVENT_POSE;

			CollisionFilterData fd1(filterData0);
			CollisionFilterData fd2(filterData1);
			if (fd1.HasDebrisFlag() || fd2.HasDebrisFlag())
			{
				if (fd1.HasDebrisFlag() == fd2.HasDebrisFlag() || fd1.HasMonsterFlag() || fd2.HasMonsterFlag()
					|| (fd1.HasProjectileFlag() && fd2.HasCharacterFlag()) || (fd2.HasProjectileFlag() && fd1.HasCharacterFlag()))
					return PxFilterFlag::eSUPPRESS;
				pairFlags = PxPairFlag::eCONTACT_DEFAULT | PxPairFlag::eDETECT_CCD_CONTACT | PxPairFlag::eNOTIFY_TOUCH_FOUND;
			}

			if (fd1.HasConveyorFlag() || fd2.HasConveyorFlag()) {
				pairFlags |= PxPairFlag::eMODIFY_CONTACTS;
			}

			return PxFilterFlag::eDEFAULT;
		};
	
	m_pScene = m_pPhysics->createScene(sceneDesc);
	m_flVehicleDensity = k_DefaultDensity * 0.5f;

	if (DebugEnabled())
	{
		PxPvdSceneClient *pvdClient = m_pScene->getScenePvdClient();
		m_pScene->setVisualizationParameter(PxVisualizationParameter::eSCALE, 1.0f); // disable on release build because performance impact
		m_pScene->setVisualizationParameter(PxVisualizationParameter::eCOLLISION_SHAPES, 1.0f);
		m_pScene->setVisualizationParameter(PxVisualizationParameter::eCONTACT_POINT, 1.0f);
		m_pScene->setVisualizationParameter(PxVisualizationParameter::eCONTACT_NORMAL, 1.0f);
		m_pScene->setVisualizationParameter(PxVisualizationParameter::eBODY_AXES, 1.0f);

		if (pvdClient)
		{
			pvdClient->setScenePvdFlag(PxPvdSceneFlag::eTRANSMIT_CONSTRAINTS, true);
			pvdClient->setScenePvdFlag(PxPvdSceneFlag::eTRANSMIT_CONTACTS, true);
			pvdClient->setScenePvdFlag(PxPvdSceneFlag::eTRANSMIT_SCENEQUERIES, true);
		}
	}

	m_pDefaultMaterial = m_pPhysics->createMaterial(0.5f, 0.5f, 0.0f);
	m_pConveyorMaterial = m_pPhysics->createMaterial(1.0f, 1.0f, 0.0f);
}

void CPhysicPhysX :: FreePhysic( void )
{
	ClearPxwmOwnerMeshes();
	ClearVehicles();
	ClearRopes();
	if (m_pScene) m_pScene->release();
	if (m_pCooking) m_pCooking->release();
	if (m_pDispatcher) m_pDispatcher->release();
	if (m_pPhysics) m_pPhysics->release();
	if (m_pVisualDebugger) 
	{
		PxPvdTransport *transport = m_pVisualDebugger->getTransport();
		m_pVisualDebugger->release();
		if (transport) {
			transport->release();
		}
	}

	PxCloseExtensions();
	if (m_pFoundation) m_pFoundation->release();

	m_debugRenderer.reset();
	m_eventHandler.reset();
	m_contactModifyCallback.reset();
	m_holdableController.reset();

	m_pScene = nullptr;
	m_pCooking = nullptr;
	m_pPhysics = nullptr;
	m_pVisualDebugger = nullptr;
	m_pFoundation = nullptr;
}

void CPhysicPhysX :: Update( float flTimeDelta )
{
	ZoneScoped;
	if( !m_pScene || GET_SERVER_STATE() != SERVER_ACTIVE )
		return;

	if( g_psv_gravity )
	{
		// clamp gravity
		if( g_psv_gravity->value < 0.0f )
			CVAR_SET_FLOAT( "sv_gravity", 0.0f );
		if( g_psv_gravity->value > 800.0f )
			CVAR_SET_FLOAT( "sv_gravity", 800.0f );

		PxVec3 gravity = m_pScene->getGravity();
		if( gravity.z != -( g_psv_gravity->value ))
		{
			ALERT( at_aiconsole, "gravity changed from %g to %g\n", gravity.z, -(g_psv_gravity->value));
			gravity.z = -(g_psv_gravity->value);
			m_pScene->setGravity( gravity );
		}
	}

	HandleEvents();

	double stepSize = k_SimulationStepSize;
	if( flTimeDelta > 0.0f && UTIL_FixedStepsPerSecond() > 0.0f )
	{
		// divide a fixed frame evenly, otherwise the number of steps in it alternates
		const int numSteps = Q_max( 1, (int)ceil( flTimeDelta / k_SimulationStepSize - 0.01 ));
		stepSize = flTimeDelta / (double)numSteps;
		m_flAccumulator = flTimeDelta + stepSize * 0.5;
	}
	else m_flAccumulator += flTimeDelta;

	while (m_flAccumulator > stepSize)
	{
		m_flAccumulator -= stepSize;
		m_holdableController->ApplyForces();
		ApplyWaterForces();	// a force lasts for one step
		ApplyProjectileForces();
		StepVehicles( stepSize );
		m_pScene->simulate(stepSize);
		m_pScene->fetchResults(true);

		PxSimulationStatistics stats;
		m_pScene->getSimulationStatistics(stats);
		m_adaptiveDispatcher->SetActiveBodies(stats.nbActiveDynamicBodies);
	}
}

void CPhysicPhysX :: EndFrame( void )
{
	if( !m_pScene || GET_SERVER_STATE() != SERVER_ACTIVE )
		return;

	// fill physics stats
	if( !p_speeds || p_speeds->value <= 0.0f )
		return;

	PxSimulationStatistics stats;
	m_pScene->getSimulationStatistics( stats );

	switch( (int)p_speeds->value )
	{
	case 1:
		Q_snprintf(p_speeds_msg, sizeof(p_speeds_msg), 
			"%3i active dynamic bodies\n%3i static bodies\n%3i dynamic bodies",
			stats.nbActiveDynamicBodies, 
			stats.nbStaticBodies, 
			stats.nbDynamicBodies
		);
		break;		
	}
}

void CPhysicPhysX :: RemoveBody( edict_t *pEdict )
{
	if( !m_pScene || !pEdict || pEdict->free )
		return; // scene purge all the objects automatically

	CBaseEntity *pEntity = CBaseEntity::Instance( pEdict );
	PxActor *pActor = ActorFromEntity( pEntity );

	if (pActor)
	{
		m_eventHandler->forgetActor(pActor);
		m_pScene->removeActor(*pActor);
		pActor->release();
	}
	pEntity->m_pUserData = nullptr;
}

PxActor *CPhysicPhysX :: ActorFromEntity( CBaseEntity *pObject )
{
	// The world entity is index 0, so FNullEnt() treats it as null even
	// though it owns the static scene actor in the PXWM/Solid_CUSTOM path.
	if( !pObject || !pObject->m_pUserData )
		return NULL;
	if( pObject->edict() != INDEXENT(0) && FNullEnt( pObject ))
		return NULL;
#if defined (HAS_PHYSIC_VEHICLE)
	if( pObject->m_iActorType == ACTOR_VEHICLE )
	{
		NxVehicle	*pVehicle = (NxVehicle *)pObject->m_pUserData;
		return pVehicle->getActor();
	}
#endif
	return (PxActor *)pObject->m_pUserData;
}

physx::PxBounds3 CPhysicPhysX::GetIntersectionBounds(const physx::PxBounds3 &a, const physx::PxBounds3 &b)
{
	if (!a.intersects(b)) {
		return PxBounds3::empty();
	}

	PxBounds3 result;
	result.minimum.x = std::max(a.minimum.x, b.minimum.x);
	result.minimum.y = std::max(a.minimum.y, b.minimum.y);
	result.minimum.z = std::max(a.minimum.z, b.minimum.z);
	result.maximum.x = std::min(a.maximum.x, b.maximum.x);
	result.maximum.y = std::min(a.maximum.y, b.maximum.y);
	result.maximum.z = std::min(a.maximum.z, b.maximum.z);
	return result;
}

CBaseEntity *CPhysicPhysX :: EntityFromActor( PxActor *pObject )
{
	if( !pObject || !pObject->userData )
		return NULL;

	return CBaseEntity::Instance( (edict_t *)pObject->userData );
}

bool CPhysicPhysX::CheckCollision(physx::PxRigidActor *pActor)
{
	std::vector<PxShape*> shapes;
	if (pActor->getNbShapes() > 0)
	{
		shapes.resize(pActor->getNbShapes());
		pActor->getShapes(&shapes[0], shapes.size());
		for (PxShape *shape : shapes) 
		{
			if (shape->getFlags() & PxShapeFlag::eSIMULATION_SHAPE) {
				return true;
			}
		}
	}
	return false;
}

void CPhysicPhysX::ToggleCollision(physx::PxRigidActor *pActor, bool enabled)
{
	std::vector<PxShape*> shapes;
	shapes.resize(pActor->getNbShapes());
	pActor->getShapes(&shapes[0], shapes.size());

	if (TracingStateChanges(pActor)) {
		ALERT(at_console, "PhysX: ToggleCollision( actor = %p, state = %s )\n", pActor, enabled ? "true" : "false");
	}

	for (PxShape *shape : shapes) 
	{
		bool collisionState = shape->getFlags() & PxShapeFlag::eSIMULATION_SHAPE;
		if (collisionState != enabled) 
		{
			// change state only if it's different, to avoid useless write access to API
			shape->setFlag(PxShapeFlag::eSIMULATION_SHAPE, enabled);
			shape->setFlag(PxShapeFlag::eSCENE_QUERY_SHAPE, enabled);
		}
	}
}

void CPhysicPhysX :: BlastPush( CBaseEntity *pEntity, const Vector &velocity )
{
	PxActor *pActor = ActorFromEntity( pEntity );
	PxRigidDynamic *pBody = pActor ? pActor->is<PxRigidDynamic>() : nullptr;
	if( !pBody || pBody->getRigidBodyFlags().isSet( PxRigidBodyFlag::eKINEMATIC ))
		return;

	// a piece of 16 units gets the full speed
	const PxVec3 size = pBody->getWorldBounds().getDimensions();
	const float volume = Q_max( size.x * size.y * size.z, 1.0f );
	const float share = bound( 0.15f, cbrtf( 4096.0f / volume ), 1.2f );

	pBody->addForce( PxVec3( velocity * share ), PxForceMode::eVELOCITY_CHANGE );
	pBody->addTorque( PxVec3( RANDOM_FLOAT( -1.0f, 1.0f ), RANDOM_FLOAT( -1.0f, 1.0f ), RANDOM_FLOAT( -1.0f, 1.0f )) * ( 8.0f * share ),
		PxForceMode::eVELOCITY_CHANGE );
}

// Turns a body into debris that disturbs nobody and settles soon
void CPhysicPhysX :: MakeDebris( CBaseEntity *pEntity, bool projectile )
{
	PxActor *pActor = ActorFromEntity( pEntity );
	PxRigidDynamic *pBody = pActor ? pActor->is<PxRigidDynamic>() : nullptr;
	PxShape *pShape = nullptr;
	if( !pBody || pBody->getShapes( &pShape, 1 ) < 1 )
		return;

	CollisionFilterData filterData;
	filterData.SetDebrisFlag( true );
	filterData.SetProjectileFlag( projectile );
	pShape->setSimulationFilterData( filterData.ToNativeType( ));
	m_pScene->resetFiltering( *pBody );
	pBody->setMaxDepenetrationVelocity( 100.0f );	// it may appear in something
	pBody->setMaxAngularVelocity( 20.0f );
	pBody->setAngularDamping( 1.0f );
}

void *CPhysicPhysX :: CreateVehicle( CBaseEntity *pObject, string_t scriptName )
{
#if defined (HAS_PHYSIC_VEHICLE)
	NxBoxShapeDesc	boxShapes[MAXSTUDIOBONES];
	vehicleparams_t	vehicleParams;
	NxVehicleDesc	vehicleDesc;
	int		i, j, index;
	int		wheel_count;
	Vector		wheel_pos;

	if( UTIL_GetModelType( pObject->pev->modelindex ) != mod_studio )
	{
		ALERT( at_error, "CreateVehicle: not a studio model\n" );
		return NULL;
          }

	if( !ParseVehicleScript( STRING( scriptName ), vehicleParams ))
	{
		ALERT( at_error, "CreateVehicle: couldn't load %s\n", STRING( scriptName ));
		return NULL;
    }

	model_t *smodel = (model_t *)MODEL_HANDLE( pObject->pev->modelindex );
	studiohdr_t *phdr = (studiohdr_t *)smodel->cache.data;

	if( !phdr || phdr->numbones < 1 )
	{
		ALERT( at_error, "CreateVehicle: bad model header\n" );
		return NULL;
	}

	// compute default pose for building mesh from
	mstudioseqdesc_t *pseqdesc = (mstudioseqdesc_t *)((byte *)phdr + phdr->seqindex);
	mstudioseqgroup_t *pseqgroup = (mstudioseqgroup_t *)((byte *)phdr + phdr->seqgroupindex) + pseqdesc->seqgroup;
	mstudioattachment_t	*pattachment = (mstudioattachment_t *) ((byte *)phdr + phdr->attachmentindex);
	mstudioanim_t *panim = (mstudioanim_t *)((byte *)phdr + pseqgroup->data + pseqdesc->animindex);
	mstudiobone_t *pbone = (mstudiobone_t *)((byte *)phdr + phdr->boneindex);
	static Vector pos[MAXSTUDIOBONES];
	static Vector4D q[MAXSTUDIOBONES];

	for( i = 0; i < phdr->numbones; i++, pbone++, panim++ )
	{
		StudioCalcBoneQuaterion( pbone, panim, q[i] );
		StudioCalcBonePosition( pbone, panim, pos[i] );
	}

	pbone = (mstudiobone_t *)((byte *)phdr + phdr->boneindex);
	matrix4x4	transform, bonematrix, bonetransform[MAXSTUDIOBONES];
	transform.Identity();

	// compute bones for default anim
	for( i = 0; i < phdr->numbones; i++ ) 
	{
		// initialize bonematrix
		bonematrix = matrix3x4( pos[i], q[i] );

		if( pbone[i].parent == -1 ) 
			bonetransform[i] = transform.ConcatTransforms( bonematrix );
		else bonetransform[i] = bonetransform[pbone[i].parent].ConcatTransforms( bonematrix );
	}

	// create body vehicle from hitboxes
	for( i = 0; i < phdr->numhitboxes; i++ )
	{
		mstudiobbox_t	*pbbox = (mstudiobbox_t *)((byte *)phdr + phdr->hitboxindex);
		vec3_t		tmp, p[8], mins, maxs, size, pos;

		ClearBounds( mins , maxs );

		for( j = 0; j < 8; j++ )
		{
			tmp[0] = (j & 1) ? pbbox[i].bbmin[0] : pbbox[i].bbmax[0];
			tmp[1] = (j & 2) ? pbbox[i].bbmin[1] : pbbox[i].bbmax[1];
			tmp[2] = (j & 4) ? pbbox[i].bbmin[2] : pbbox[i].bbmax[2];
			p[j] = bonetransform[pbbox[i].bone].VectorTransform( tmp );
			AddPointToBounds( p[j], mins, maxs );
		}

		boxShapes[i].dimensions.set( NxVec3( maxs - mins ) * 0.5 );		// half-size
		boxShapes[i].localPose.t.set( NxVec3(( mins + maxs ) * 0.5f ));	// origin
		vehicleDesc.carShapes.pushBack( &boxShapes[i] );
	}

	vehicleDesc.mass = 1200.0f;
	vehicleDesc.digitalSteeringDelta = 0.04f;
	vehicleDesc.steeringMaxAngle = 30.0f;
	vehicleDesc.motorForce = 3500.0f;
	vehicleDesc.centerOfMass.set( -24, 0, -16 );
	vehicleDesc.maxVelocity = 60.0f;
	float scale = 32.0f;

	NxVehicleMotorDesc motorDesc;
	NxVehicleGearDesc gearDesc;
	NxWheelDesc wheelDesc[VEHICLE_MAX_WHEEL_COUNT];
	NxReal wheelRadius = 20.0f;

	gearDesc.setToCorvette();
	motorDesc.setToCorvette();

	vehicleDesc.motorDesc = &motorDesc;
	vehicleDesc.gearDesc = &gearDesc;

	// setup wheels
	for( i = wheel_count = 0; i < vehicleParams.axleCount; i++ )
	{
		axleparams_t *axle = &vehicleParams.axles[i];

		for( j = 0; j < axle->wheelsPerAxle; j++ )
		{
			wheelparams_t *wheel = &axle->wheels[j];
			NxU32 flags = NX_WF_USE_WHEELSHAPE;

			wheelDesc[wheel_count].wheelApproximation = 10;
			wheelDesc[wheel_count].wheelRadius = wheel->radius;
			wheelDesc[wheel_count].wheelWidth = 0.1f * scale;	// FIXME
			wheelDesc[wheel_count].wheelSuspension = axle->suspension.springHeight;
			wheelDesc[wheel_count].springRestitution = axle->suspension.springConstant;
			wheelDesc[wheel_count].springDamping = axle->suspension.springDamping;
			wheelDesc[wheel_count].springBias = axle->suspension.springDampingCompression;
			wheelDesc[wheel_count].maxBrakeForce = axle->suspension.brakeForce;
			wheelDesc[wheel_count].frictionToFront = wheel->frontFriction;
			wheelDesc[wheel_count].frictionToSide = wheel->sideFriction;
			wheelDesc[wheel_count].wheelPoseParamIndex = pObject->LookupPoseParameter( wheel->wheelName );
			wheelDesc[wheel_count].suspensionPoseParamIndex = pObject->LookupPoseParameter( wheel->suspensionName );

			// set wheel flags
			if( axle->steerable )
				SetBits( flags, NX_WF_STEERABLE_INPUT );

			if( axle->driven )
				SetBits( flags, NX_WF_ACCELERATED );

			if( axle->affectBrake )
				SetBits( flags, NX_WF_AFFECTED_BY_HANDBRAKE );

			wheelDesc[wheel_count].wheelFlags = flags;

			// set wheel position
			if(( index = FindAttachmentByName( phdr, wheel->attachmentName )) != -1 )
			{
				wheel_pos = bonetransform[pattachment[index].bone].VectorTransform( pattachment[i].org );
				wheelDesc[wheel_count].position.set( NxVec3( wheel_pos ));
			}
			vehicleDesc.carWheels.pushBack( &wheelDesc[wheel_count] );
			wheel_count++;
		}
	}

	vehicleDesc.steeringSteerPoint.set( 1.8 * scale, 0, 0 );
	vehicleDesc.steeringTurnPoint.set( -1.5 * scale, 0, 0 );

	NxVehicle *pVehicle = NxVehicle :: createVehicle( m_pScene, pObject, &vehicleDesc );

	if( !pVehicle )
	{
		ALERT( at_error, "failed to create vehicle from entity %s\n", pObject->GetClassname( ));
		return NULL;
	}

	// get steer controller index
	pVehicle->steerPoseParamIndex = pObject->LookupPoseParameter( vehicleParams.steering.steeringName );

	NxActor *pActor = pVehicle->getActor();

	if( !pActor )
	{
		ALERT( at_error, "failed to create vehicle from entity %s\n", pObject->GetClassname( ));
		delete pVehicle;
		return NULL;
	}

	pActor->setName( pObject->GetClassname( ));

	NxMat34 pose;
	float mat[16];
	matrix4x4( pObject->GetAbsOrigin(), pObject->GetAbsAngles(), 1.0f ).CopyToArray( mat );

	pose.setColumnMajor44( mat );
	pActor->setGlobalPose( pose );
	pActor->setLinearVelocity( pObject->GetLocalVelocity() );
	pActor->setAngularVelocity( pObject->GetLocalAvelocity() );

	return pVehicle;
#else
	return NULL;
#endif
}

void CPhysicPhysX :: UpdateVehicle( CBaseEntity *pObject )
{
#if defined (HAS_PHYSIC_VEHICLE)
	if( !pObject || pObject->m_iActorType != ACTOR_VEHICLE )
		return;

	NxVehicle *pVehicle = (NxVehicle *)pObject->m_pUserData;

	for( NxU32 i = 0; i < pVehicle->getNbWheels(); i++ )
	{
		NxWheel *pWheel = (NxWheel *)pVehicle->getWheel( i );	

		pObject->SetPoseParameter( pWheel->wheelPoseParamIndex, -pWheel->getRollAngle( ));
		pObject->SetPoseParameter( pWheel->suspensionPoseParamIndex, pWheel->getSuspensionHeight( ));
	}

	CBaseEntity *pDriver = pObject->GetVehicleDriver();

	if( pDriver != NULL )
	{
		bool left = !!FBitSet( pDriver->pev->button, IN_MOVELEFT );
		bool right = !!FBitSet( pDriver->pev->button, IN_MOVERIGHT );
		bool forward = !!FBitSet( pDriver->pev->button, IN_FORWARD );
		bool backward = !!FBitSet( pDriver->pev->button, IN_BACK );
		bool handBrake = !!FBitSet( pDriver->pev->button, IN_JUMP );

		NxReal steering = 0;
		if( left && !right) steering = -1;
		else if (right && !left) steering = 1;
		NxReal acceleration = 0;
		if (forward && !backward) acceleration = -1;
		else if (backward && !forward) acceleration = 1;

		pVehicle->control( steering, false, acceleration, false, handBrake );
		pObject->SetPoseParameter( pVehicle->steerPoseParamIndex, pVehicle->getSteeringAngle() );
	}

	pVehicle->updateVehicle( gpGlobals->frametime );
#endif
}

bool CPhysicPhysX::UpdateEntityTransform( CBaseEntity *pEntity )
{
	PxActor *pActor = ActorFromEntity(pEntity);
	if (!pActor)
		return false;

	PxRigidDynamic *pDynamicActor = pActor->is<PxRigidDynamic>();
	if (!pDynamicActor || pDynamicActor->isSleeping())
		return false;

	PxTransform pose = pDynamicActor->getGlobalPose();
	matrix4x4 m( PxMat44(pose).front() );

	Vector angles = m.GetAngles();
	Vector origin = m.GetOrigin();

	// store actor velocities too
	pEntity->SetLocalVelocity( pDynamicActor->getLinearVelocity() );
	pEntity->SetLocalAvelocity( pDynamicActor->getAngularVelocity() );
	Vector vecPrevOrigin = pEntity->GetAbsOrigin();

	pEntity->SetLocalAngles( angles );
	pEntity->SetLocalOrigin( origin );
	pEntity->RelinkEntity( TRUE, &vecPrevOrigin );

	return true;
}

bool CPhysicPhysX :: UpdateActorPos( CBaseEntity *pEntity )
{
	PxActor *pActor = ActorFromEntity(pEntity);
	if (!pActor)
		return false;

	PxRigidActor *pRigidActor = pActor->is<PxRigidActor>();
	if (!pRigidActor)
		return false;

	float mat[16];
	matrix4x4 m( pEntity->GetAbsOrigin(), pEntity->GetAbsAngles(), 1.0f );
	m.CopyToArray( mat );

	PxTransform pose = PxTransform(PxMat44(mat));
	pRigidActor->setGlobalPose( pose );

	PxRigidDynamic *pRigidDynamic = pActor->is<PxRigidDynamic>();
	if (!(pRigidDynamic->getRigidBodyFlags() & PxRigidBodyFlag::eKINEMATIC))
	{
		pRigidDynamic->setLinearVelocity( pEntity->GetLocalVelocity() );
		pRigidDynamic->setAngularVelocity( pEntity->GetLocalAvelocity() );
	}

	return true;
}

bool CPhysicPhysX :: IsBodySleeping( CBaseEntity *pEntity )
{
	PxActor *pActor = ActorFromEntity(pEntity);
	if (!pActor)
		return false;

	PxRigidDynamic *pDynamicActor = pActor->is<PxRigidDynamic>();
	if (!pDynamicActor)
		return false;

	return pDynamicActor->isSleeping();
}

void CPhysicPhysX :: UpdateEntityAABB( CBaseEntity *pEntity )
{
	PxActor *pActor = ActorFromEntity( pEntity );
	if (!pActor)
		return;

	PxRigidActor *pRigidActor = pActor->is<PxRigidActor>();
	if (!pRigidActor || pRigidActor->getNbShapes() <= 0)
		return;

	PxBounds3 actorBounds = pRigidActor->getWorldBounds();
	ClearBounds( pEntity->pev->absmin, pEntity->pev->absmax );
	AddPointToBounds( actorBounds.minimum, pEntity->pev->absmin, pEntity->pev->absmax );
	AddPointToBounds( actorBounds.maximum, pEntity->pev->absmin, pEntity->pev->absmax );

	pEntity->pev->mins = pEntity->pev->absmin - pEntity->pev->origin;
	pEntity->pev->maxs = pEntity->pev->absmax - pEntity->pev->origin;
	pEntity->pev->size = pEntity->pev->maxs - pEntity->pev->mins;
}

void CPhysicPhysX :: SetAngles( CBaseEntity *pEntity, const Vector &angles )
{
	PxActor *pActor = ActorFromEntity( pEntity );
	if( !pActor ) 
		return;

	if (TracingStateChanges(pActor)) 
	{
		ALERT(at_console, "PhysX: SetAngles( entity = %p, angles = (%.2f, %.2f, %.2f) )\n", 
			pEntity, angles.x, angles.y, angles.z);
	}

	matrix3x3 m(angles);
	PxRigidDynamic *pRigidDynamic = pActor->is<PxRigidDynamic>();
	PxTransform transform = pRigidDynamic->getGlobalPose();
	transform.q = PxQuat(PxMat33( m ));
	pRigidDynamic->setGlobalPose(transform);
}

void CPhysicPhysX :: SetOrigin( CBaseEntity *pEntity, const Vector &origin )
{
	PxActor *pActor = ActorFromEntity( pEntity );
	if( !pActor ) 
		return;

	if (TracingStateChanges(pActor)) 
	{
		ALERT(at_console, "PhysX: SetOrigin( entity = %p, origin = (%.2f, %.2f, %.2f) )\n", 
			pEntity, origin.x, origin.y, origin.z);
	}

	PxRigidDynamic *pRigidDynamic = pActor->is<PxRigidDynamic>();
	PxTransform transform = pRigidDynamic->getGlobalPose();
	transform.p = origin;
	pRigidDynamic->setGlobalPose(transform);
}

void CPhysicPhysX :: SetVelocity( CBaseEntity *pEntity, const Vector &velocity )
{
	PxActor *pActor = ActorFromEntity( pEntity );
	if( !pActor ) 
		return;

	if (TracingStateChanges(pActor)) 
	{
		ALERT(at_console, "PhysX: SetVelocity( entity = %p, velocity = (%.2f, %.2f, %.2f) )\n", 
			pEntity, velocity.x, velocity.y, velocity.z);
	}

	PxRigidDynamic *pRigidDynamic = pActor->is<PxRigidDynamic>();
	pRigidDynamic->setLinearVelocity( velocity );
}

void CPhysicPhysX :: SetAvelocity( CBaseEntity *pEntity, const Vector &velocity )
{
	PxActor *pActor = ActorFromEntity( pEntity );
	if( !pActor ) 
		return;

	if (TracingStateChanges(pActor)) 
	{
		ALERT(at_console, "PhysX: SetAvelocity( entity = %p, velocity = (%.2f, %.2f, %.2f) )\n", 
			pEntity, velocity.x, velocity.y, velocity.z);
	}

	PxRigidDynamic *pRigidDynamic = pActor->is<PxRigidDynamic>();
	pRigidDynamic->setAngularVelocity( velocity );
}

void CPhysicPhysX :: MoveObject( CBaseEntity *pEntity, const Vector &finalPos )
{
	PxActor *pActor = ActorFromEntity( pEntity );
	if( !pActor ) 
		return;

	if (TracingStateChanges(pActor)) 
	{
		ALERT(at_console, "PhysX: MoveObject( entity = %p, finalPos = (%.2f, %.2f, %.2f) )\n", 
			pEntity, finalPos.x, finalPos.y, finalPos.z);
	}

	PxRigidDynamic *pRigidDynamic = pActor->is<PxRigidDynamic>();
	PxTransform pose = pRigidDynamic->getGlobalPose();
	pose.p = finalPos;
	pRigidDynamic->setKinematicTarget(pose);
}

void CPhysicPhysX :: RotateObject( CBaseEntity *pEntity, const Vector &finalAngle )
{
	PxActor *pActor = ActorFromEntity( pEntity );
	if( !pActor ) 
		return;

	if (TracingStateChanges(pActor)) 
	{
		ALERT(at_console, "PhysX: RotateObject( entity = %p, finalAngle = (%.2f, %.2f, %.2f) )\n", 
			pEntity, finalAngle.x, finalAngle.y, finalAngle.z);
	}

	PxRigidDynamic *pRigidDynamic = pActor->is<PxRigidDynamic>();
	PxTransform pose = pRigidDynamic->getGlobalPose();
	matrix3x3 m(finalAngle);
	pose.q = PxQuat(PxMat33(m));
	pRigidDynamic->setKinematicTarget(pose);
}

void CPhysicPhysX :: SetLinearMomentum( CBaseEntity *pEntity, const Vector &momentum )
{
	PxActor *pActor = ActorFromEntity(pEntity);
	if (!pActor)
		return;

	PxRigidBody *pRigidBody = pActor->is<PxRigidBody>();
	if (!pRigidBody)
		return;

	PxVec3 targetMomentum( momentum );
	PxVec3 currentMomentum = pRigidBody->getLinearVelocity() * pRigidBody->getMass();
	pRigidBody->addForce( targetMomentum - currentMomentum, PxForceMode::eIMPULSE );
}

void CPhysicPhysX :: AddImpulse( CBaseEntity *pEntity, const Vector &impulse, const Vector &position, float factor )
{
	PxActor *pActor = ActorFromEntity( pEntity );
	if (!pActor) 
		return;

	PxRigidBody *pRigidBody = pActor->is<PxRigidBody>();
	if (!pRigidBody)
		return;

	PxRigidBodyExt::addForceAtPos(*pRigidBody, PxVec3(impulse * factor), position, PxForceMode::eIMPULSE);
}

void CPhysicPhysX :: AddForce( CBaseEntity *pEntity, const Vector &force, ForceMode mode )
{
	PxActor *pActor = ActorFromEntity( pEntity );
	if( !pActor ) 
		return;

	PxRigidBody *pRigidBody = pActor->is<PxRigidBody>();
	if( !pRigidBody ) 
		return;

	switch( mode )
	{
		case ForceMode::Impulse: pRigidBody->addForce( force, PxForceMode::eIMPULSE ); break;
		case ForceMode::VelocityChange: pRigidBody->addForce( force, PxForceMode::eVELOCITY_CHANGE ); break;
		case ForceMode::Acceleration: pRigidBody->addForce( force, PxForceMode::eACCELERATION ); break;
		default: pRigidBody->addForce( force, PxForceMode::eFORCE ); break;
	}
}

void CPhysicPhysX :: AddTorque( CBaseEntity *pEntity, const Vector &torque, ForceMode mode )
{
	PxActor *pActor = ActorFromEntity( pEntity );
	if( !pActor ) 
		return;

	PxRigidBody *pRigidBody = pActor->is<PxRigidBody>();
	if( !pRigidBody ) 
		return;

	switch( mode )
	{
		case ForceMode::Impulse: pRigidBody->addTorque( torque, PxForceMode::eIMPULSE ); break;
		case ForceMode::VelocityChange: pRigidBody->addTorque( torque, PxForceMode::eVELOCITY_CHANGE ); break;
		case ForceMode::Acceleration: pRigidBody->addTorque( torque, PxForceMode::eACCELERATION ); break;
		default: pRigidBody->addTorque( torque, PxForceMode::eFORCE ); break;
	}
}

void CPhysicPhysX :: SetHoldableTarget( CBaseEntity *pEntity, const Vector &targetOrigin, const Vector4D &targetQuat )
{
	m_holdableController->SetTarget( pEntity, targetOrigin, targetQuat );
}

void CPhysicPhysX :: ClearHoldableTarget( CBaseEntity *pEntity )
{
	m_holdableController->ClearTarget( pEntity );
}

void CPhysicPhysX :: GetTransform( CBaseEntity *pEntity, matrix4x4 &out )
{
	PxActor *pActor = ActorFromEntity( pEntity );
	if( !pActor )
		return;

	PxRigidBody *pRigidBody = pActor->is<PxRigidBody>();
	if( !pRigidBody )
		return;

	PxTransform pose = pRigidBody->getGlobalPose();
	matrix4x4 m( PxMat44(pose).front() );
	out = m;
}

bool CPhysicPhysX::DebugEnabled() const
{
	return g_engfuncs.CheckParm("-physxdebug", nullptr) != 0;
}

bool CPhysicPhysX::TracingStateChanges(PxActor *actor) const
{
	if (DebugEnabled() && m_traceStateChanges) {
		return strcmp(actor->getName(), "func_physbox") == 0 || strcmp(actor->getName(), "env_physbox") == 0;
	}
	return false;
}

void CPhysicPhysX::HandleEvents()
{
	auto &touchEventsQueue = m_eventHandler->getTouchEventsQueue();
	while (!touchEventsQueue.empty())
	{
		auto touchEvent = touchEventsQueue.front();
		touchEventsQueue.pop(); // before the touch: it can remove bodies, which changes the queue
		edict_t *e1 = reinterpret_cast<edict_t*>(touchEvent.first->userData);
		edict_t *e2 = reinterpret_cast<edict_t*>(touchEvent.second->userData);
		DispatchTouch(e1, e2);
	}
}

// thrown bodies keep the gravity of their entity and are slowed down by water
void CPhysicPhysX::ApplyProjectileForces()
{
	const PxU32 count = m_pScene->getNbActors( PxActorTypeFlag::eRIGID_DYNAMIC );
	if( !count )
		return;

	m_actorList.resize( count );
	m_pScene->getActors( PxActorTypeFlag::eRIGID_DYNAMIC, m_actorList.data(), count );

	for( PxActor *pActor : m_actorList )
	{
		PxRigidDynamic *pBody = pActor->is<PxRigidDynamic>();
		PxShape *pShape = nullptr;
		if( !pBody || !pBody->userData || pBody->getShapes( &pShape, 1 ) < 1 )
			continue;
		// a force would wake a body which has come to rest
		if( !CollisionFilterData( pShape->getSimulationFilterData( )).HasProjectileFlag() || pBody->isSleeping( ))
			continue;

		const entvars_t &pev = reinterpret_cast<edict_t*>( pBody->userData )->v;
		const float gravity = pev.gravity != 0.0f ? pev.gravity : 1.0f;
		PxVec3 acceleration = m_pScene->getGravity() * ( gravity - 1.0f );
		if( pev.waterlevel > 0 )
		{
			acceleration -= pBody->getLinearVelocity() * 6.9f;	// half the speed after a tenth of a second

			CBaseEntity *pEntity = CBaseEntity::Instance( reinterpret_cast<edict_t*>( pBody->userData ));
			if( pEntity && pEntity->FloatsOnWater( ))
			{
				// carry the weight, and push up as soon as more than the bottom is under water
				acceleration -= m_pScene->getGravity() * gravity;
				if( pev.waterlevel > 1 )
					acceleration.z += 250.0f;
				else acceleration.z -= 100.0f;
			}
		}
		pBody->addForce( acceleration, PxForceMode::eACCELERATION );
	}
}

void CPhysicPhysX::ApplyWaterForces()
{
	auto &waterContactPairs = m_eventHandler->getWaterContactPairs();
	for (const auto &pair : waterContactPairs)
	{
		edict_t *entity = reinterpret_cast<edict_t*>(pair.objectActor->userData);
		physx::PxRigidDynamic *dynamicActor = pair.objectActor->is<PxRigidDynamic>();
		physx::PxRigidDynamic *triggerActor = pair.waterTriggerActor->is<PxRigidDynamic>();

		if (!entity || !dynamicActor || !triggerActor)
			continue;

		PxShape *pShape = nullptr;
		if (dynamicActor->getShapes(&pShape, 1) == 1 && CollisionFilterData(pShape->getSimulationFilterData()).HasProjectileFlag())
			continue;	// see ApplyProjectileForces

		if (!FBitSet(dynamicActor->getRigidBodyFlags(), PxRigidBodyFlag::eKINEMATIC))
		{
			PxBounds3 objectBounds = dynamicActor->getWorldBounds();
			PxBounds3 waterBounds = triggerActor->getWorldBounds();
			PxBounds3 intersectionBounds = GetIntersectionBounds(objectBounds, waterBounds);
			if (!intersectionBounds.isEmpty())
				AddBuoyancy( dynamicActor, intersectionBounds.getDimensions( ));
		}
	}

	ApplyWorldWaterForces();
}

// sizes: of the part of the body's bounds which is under water
void CPhysicPhysX::AddBuoyancy( PxRigidDynamic *pBody, const PxVec3 &sizes )
{
	const float displacedVolume = sizes.x * sizes.y * sizes.z;
	pBody->addForce( displacedVolume * k_WaterDensity * -PxVec3( 0.f, 0.f, -g_psv_gravity->value ));

	// in practice this velocity should be relative to water shape, since water can be moved
	PxVec3 velocityDir = pBody->getLinearVelocity();
	const float velocityMag = velocityDir.normalizeSafe();
	pBody->addForce( k_WaterLinearDragFactor * k_WaterDensity * velocityMag * velocityMag * -velocityDir );
	pBody->addTorque( k_WaterAngularDragFactor * displacedVolume * -pBody->getAngularVelocity( ));
}

// water which is a part of the map has no trigger: ask for the contents below the body
void CPhysicPhysX::ApplyWorldWaterForces()
{
	const PxU32 count = m_pScene->getNbActors( PxActorTypeFlag::eRIGID_DYNAMIC );
	if( !count )
		return;

	m_actorList.resize( count );
	m_pScene->getActors( PxActorTypeFlag::eRIGID_DYNAMIC, m_actorList.data(), count );
	const auto &waterContactPairs = m_eventHandler->getWaterContactPairs();

	for( PxActor *pActor : m_actorList )
	{
		PxRigidDynamic *pBody = pActor->is<PxRigidDynamic>();
		PxShape *pShape = nullptr;
		if( !pBody || !pBody->userData || pBody->getShapes( &pShape, 1 ) < 1 )
			continue;
		// a force would wake a body which has come to rest
		if( FBitSet( pBody->getRigidBodyFlags(), PxRigidBodyFlag::eKINEMATIC ) || pBody->isSleeping( ))
			continue;
		if( CollisionFilterData( pShape->getSimulationFilterData( )).HasProjectileFlag( ))
			continue;	// see ApplyProjectileForces
		if( std::any_of( waterContactPairs.begin(), waterContactPairs.end(), [pActor]( const auto &pair ) { return pair.objectActor == pActor; } ))
			continue;	// a func_water has it already

		const PxBounds3 bounds = pBody->getWorldBounds();
		const PxVec3 center = bounds.getCenter();
		const Vector position( center.x, center.y, center.z );
		const float bottom = bounds.minimum.z + 1.0f;
		if( UTIL_PointContents( Vector( center.x, center.y, bottom )) != CONTENTS_WATER )
			continue;

		PxVec3 sizes = bounds.getDimensions();
		sizes.z = UTIL_WaterLevel( position, bottom, bounds.maximum.z ) - bounds.minimum.z;
		AddBuoyancy( pBody, sizes );
	}
}

void CPhysicPhysX::SetupWorld(void)
{
	if (m_pSceneActor)
		return;	// already loaded

	if (!m_pSceneMesh)
	{
		ALERT(at_error, "*collision tree not ready!\n");
		return;
	}

	// get a world struct
	if ((m_pWorldModel = (model_t *)MODEL_HANDLE(1)) == NULL)
	{
		ALERT(at_error, "SetupWorld: unbale to fetch world pointer %s\n", m_szMapName);
		return;
	}

	PxRigidStatic *pActor = m_pPhysics->createRigidStatic(PxTransform(PxVec3(PxZero), PxQuat(PxIdentity)));
	PxShape *pShape = PxRigidActorExt::createExclusiveShape(*pActor, PxTriangleMeshGeometry(m_pSceneMesh), *m_pDefaultMaterial);

	pActor->setName(g_pWorld->GetClassname());
	pActor->userData = g_pWorld->edict();

	m_pScene->addActor(*pActor);
	m_pSceneActor = pActor;
	m_worldBounds = pActor->getWorldBounds();
	m_eventHandler->onWorldInit();
	m_fLoaded = true;

	// Bind the static world actor to the world edict so pmove traces can use
	// the existing SOLID_CUSTOM sweep path for PXWM triangle collisions.
	if( g_pWorld )
	{
		g_pWorld->m_iActorType = ACTOR_STATIC;
		g_pWorld->m_pUserData = pActor;
		for( int i = 0; i < 3; ++i )
		{
			g_pWorld->pev->absmin[i] = g_pWorld->pev->mins[i] = m_pWorldModel->mins[i];
			g_pWorld->pev->absmax[i] = g_pWorld->pev->maxs[i] = m_pWorldModel->maxs[i];
		}
	}
}
	
void CPhysicPhysX :: DebugDraw( void )
{
	if( !m_pPhysics || !m_pScene )
		return;

	m_debugRenderer->RenderData(m_pScene->getRenderBuffer());
}

/*
===============
P_SpeedsMessage
===============
*/
bool CPhysicPhysX :: P_SpeedsMessage( char *out, size_t size )
{
	if( !p_speeds || p_speeds->value <= 0.0f )
		return false;

	if( !out || !size ) return false;
	Q_strncpy( out, p_speeds_msg, size );

	return true;
}

/*
================
SCR_RSpeeds
================
*/
void CPhysicPhysX :: DrawPSpeeds( void )
{
	char	msg[1024];
	int	iScrWidth = CVAR_GET_FLOAT( "width" );

	if( P_SpeedsMessage( msg, sizeof( msg )))
	{
		int	x, y, height;
		char	*p, *start, *end;

		x = iScrWidth - 320;
		y = 128;

		DrawConsoleStringLen( NULL, NULL, &height );
		DrawSetTextColor( 1.0f, 1.0f, 1.0f );

		p = start = msg;
		do
		{
			end = Q_strchr( p, '\n' );
			if( end ) msg[end-start] = '\0';

			DrawConsoleString( x, y, p );
			y += height;

			if( end )
				p = end + 1;
			else
				break;
		} while( 1 );
	}
}

void CPhysicPhysX :: FreeWorld()
{
	if( !m_pScene )
		return;

	ClearVehicles();
	ClearRopes();

	PxActorTypeFlags actorFlags = (
		PxActorTypeFlag::eRIGID_STATIC |
		PxActorTypeFlag::eRIGID_DYNAMIC
	);

	std::vector<PxActor*> actors;
	actors.assign(m_pScene->getNbActors(actorFlags), nullptr);
	m_pScene->getActors(actorFlags, actors.data(), actors.size() * sizeof(actors[0]));

	// throw all bodies
	for (PxActor *actor : actors)
	{
		CBaseEntity *entity = EntityFromActor( actor );
		if (entity) {
			entity->m_pUserData = nullptr;
		}
		m_pScene->removeActor(*actor);
		actor->release();
	}

	m_holdableController->ClearAllTargets();
	m_eventHandler->onWorldShutdown();
	ClearPxwmOwnerMeshes();
	m_pSceneActor = nullptr;
}

void CPhysicPhysX :: TeleportCharacter( CBaseEntity *pEntity )
{
	PxActor *pActor = ActorFromEntity( pEntity );
	if( !pActor )
		return;

	PxRigidBody *pRigidBody = pActor->is<PxRigidBody>();
	if (pRigidBody->getNbShapes() <= 0)
		return;

	PxShape *pShape;
	pRigidBody->getShapes(&pShape, 1); // get only first shape, but it can be several
	Vector vecOffset = (pEntity->IsMonster()) ? Vector( 0, 0, pEntity->pev->maxs.z / 2.0f ) : g_vecZero;

	if (pShape->getGeometry().getType() == PxGeometryType::eBOX)
	{
		PxTransform pose = pRigidBody->getGlobalPose();
		pShape->setGeometry( PxBoxGeometry( pEntity->pev->size * k_PaddingFactor ));
		pose.p = (pEntity->GetAbsOrigin() + vecOffset);
		pRigidBody->setGlobalPose(pose);
	}
	else {
		ALERT(at_error, "TeleportCharacter: shape geometry type is not a box\n");
	}
}

void CPhysicPhysX :: TeleportActor( CBaseEntity *pEntity )
{
	PxActor *pActor = ActorFromEntity( pEntity );
	if (!pActor)
		return;

	if (TracingStateChanges(pActor)) {
		ALERT(at_console, "PhysX: TeleportActor( entity = %p )\n", pEntity);
	}

	PxRigidBody *pRigidBody = pActor->is<PxRigidBody>();
	matrix4x4 m(pEntity->GetAbsOrigin(), pEntity->GetAbsAngles(), 1.0f);
	PxTransform pose = PxTransform(PxMat44(m));
	pRigidBody->setGlobalPose( pose );
}

void CPhysicPhysX :: MoveCharacter( CBaseEntity *pEntity )
{
	if (!pEntity || pEntity->m_vecOldPosition == pEntity->pev->origin)
		return;

	PxActor *pActor = ActorFromEntity(pEntity);
	if (!pActor)
		return;

	PxRigidDynamic *pRigidBody = pActor->is<PxRigidDynamic>();
	if (pRigidBody->getNbShapes() <= 0)
		return;

	if (TracingStateChanges(pActor)) 
	{
		ALERT(at_console, 
			"PhysX: MoveCharacter( entity = %p, from = (%.2f, %.2f, %.2f), to = (%.2f, %.2f, %.2f) )\n", 
			pEntity, 
			pEntity->m_vecOldPosition.x,
			pEntity->m_vecOldPosition.y,
			pEntity->m_vecOldPosition.z,
			pEntity->pev->origin.x,
			pEntity->pev->origin.y,
			pEntity->pev->origin.z
		);
	}

	PxShape *pShape;
	pRigidBody->getShapes(&pShape, 1); // get only first shape, but it can be several

	if (pEntity->IsPlayer())
	{
		// if we're in NOCLIP or FLY (ladder climbing) mode - disable collisions
		if (pEntity->pev->movetype != MOVETYPE_WALK)
			ToggleCollision(pRigidBody, false);
		else
			ToggleCollision(pRigidBody, true);
	}

	UpdateCharacterBounds(pEntity, pShape);
	Vector vecOffset = (pEntity->IsMonster()) ? Vector(0, 0, pEntity->pev->maxs.z / 2.0f) : g_vecZero;
	PxTransform pose = pRigidBody->getGlobalPose();
	pose.p = (pEntity->GetAbsOrigin() + vecOffset);
	pRigidBody->setKinematicTarget(pose);
	pEntity->m_vecOldPosition = pEntity->GetAbsOrigin(); // update old position
}

void CPhysicPhysX::UpdateCharacterBounds(CBaseEntity *pEntity, PxShape *pShape)
{
	if (pEntity->pev->size == pEntity->m_vecOldBounds)
		return;

	PxBoxGeometry box;
	box.halfExtents = pEntity->pev->size * k_PaddingFactor;
	pShape->setGeometry(box);
	pEntity->m_vecOldBounds = pEntity->pev->size;
}

void CPhysicPhysX :: MoveKinematic( CBaseEntity *pEntity )
{
	if( !pEntity || ( pEntity->pev->movetype != MOVETYPE_PUSH && pEntity->pev->movetype != MOVETYPE_PUSHSTEP ))
		return;	// probably not a mover

	PxActor *pActor = ActorFromEntity( pEntity );
	if( !pActor )
		return;

	PxRigidDynamic *pRigidBody = pActor->is<PxRigidDynamic>();
	if (pRigidBody->getNbShapes() <= 0)
		return;

	if( pEntity->pev->solid == SOLID_NOT || pEntity->pev->solid == SOLID_TRIGGER )
		ToggleCollision(pRigidBody, false);
	else 
		ToggleCollision(pRigidBody, true);

	PxTransform pose;
	matrix4x4 m( pEntity->GetAbsOrigin(), pEntity->GetAbsAngles( ), 1.0f );

	// complex move for kinematic entities
	pose = PxTransform(PxMat44(m));
	pRigidBody->setKinematicTarget( pose );
}

void CPhysicPhysX :: EnableCollision( CBaseEntity *pEntity, int fEnable )
{
	PxActor *pActor = ActorFromEntity(pEntity);
	if (!pActor)
		return;

	PxRigidDynamic *pRigidBody = pActor->is<PxRigidDynamic>();
	if (pRigidBody->getNbShapes() <= 0)
		return;

	if (TracingStateChanges(pActor)) {
		ALERT(at_console, "PhysX: EnableCollision( entity = %p, state = %s )\n", pEntity, fEnable ? "true" : "false");
	}

	if (fEnable)
	{
		ToggleCollision(pRigidBody, true);
		pActor->setActorFlag(PxActorFlag::eVISUALIZATION, true);
	}
	else
	{
		ToggleCollision(pRigidBody, false);
		pActor->setActorFlag(PxActorFlag::eVISUALIZATION, false);
	}
}

void CPhysicPhysX :: MakeKinematic( CBaseEntity *pEntity, int fEnable )
{
	PxActor *pActor = ActorFromEntity( pEntity );
	if (!pActor)
		return;

	PxRigidBody *pRigidBody = pActor->is<PxRigidBody>();
	if (!pRigidBody || pRigidBody->getNbShapes() <= 0)
		return;

	if (TracingStateChanges(pActor)) {
		ALERT(at_console, "PhysX: MakeKinematic( entity = %p, state = %s )\n", pEntity, fEnable ? "true" : "false");
	}

	if (fEnable)
		pRigidBody->setRigidBodyFlag(PxRigidBodyFlag::eKINEMATIC, true);
	else
		pRigidBody->setRigidBodyFlag(PxRigidBodyFlag::eKINEMATIC, false);
}

void CPhysicPhysX :: SweepTest( CBaseEntity *pTouch, const Vector &start, const Vector &mins, const Vector &maxs, const Vector &end, trace_t *tr )
{
	PxActor *pActor = ActorFromEntity( pTouch );
	if (!pActor)
	{
		// bad actor?
		tr->allsolid = false;
		return;
	}

	PxRigidActor *pRigidActor = pActor->is<PxRigidActor>();
	if (!pRigidActor || pRigidActor->getNbShapes() <= 0 || !CheckCollision(pRigidActor))
	{
		// bad actor?
		tr->allsolid = false;
		return;
	}

	Vector trace_mins, trace_maxs;
	UTIL_MoveBounds(start, mins, maxs, end, trace_mins, trace_maxs);

	// NOTE: pmove code completely ignore a bounds checking. So we need to do it here
	if (!BoundsIntersect(trace_mins, trace_maxs, pTouch->pev->absmin, pTouch->pev->absmax))
	{
		tr->allsolid = false;
		return;
	}

	DecomposedShape shape;
	model_t *mod = (model_t *)MODEL_HANDLE(pTouch->pev->modelindex);

	auto &meshDescFactory = CMeshDescFactory::Instance();
	clipfile::GeometryType geomType = ShapeTypeToGeomType(shape.GetGeometryType(pRigidActor));
	CMeshDesc &cookedMesh = meshDescFactory.CreateObject(pTouch->pev->modelindex, pTouch->pev->body, pTouch->pev->skin, geomType);

	if (!cookedMesh.GetMesh())
	{
		const bool presentInCache = cookedMesh.PresentInCache();
		if (!presentInCache)
		{
			// update cache or build from scratch
			Vector triangle[3];
			if (!shape.Triangulate(pRigidActor))
			{
				// failed to triangulate, unsupported mesh type, so skip them
				tr->allsolid = false;
				return;
			}

			cookedMesh.SetDebugName(pTouch->GetModel());
			cookedMesh.InitMeshBuild(shape.GetTrianglesCount());

			// FIXME: store all meshes as local and use capsule instead of bbox
			const auto &indexBuffer = shape.GetIndexBuffer();
			const auto &vertexBuffer = shape.GetVertexBuffer();
			for (size_t i = 0; i < shape.GetTrianglesCount(); i++)
			{
				uint32_t i0 = indexBuffer[3 * i];
				uint32_t i1 = indexBuffer[3 * i + 1];
				uint32_t i2 = indexBuffer[3 * i + 2];
				vec3_t v0 = vertexBuffer[i0];
				vec3_t v1 = vertexBuffer[i1];
				vec3_t v2 = vertexBuffer[i2];
				triangle[0] = v0;
				triangle[1] = v1;
				triangle[2] = v2;
				cookedMesh.AddMeshTrinagle(triangle);
			}
		}
		else {
			cookedMesh.LoadFromCacheFile();
		}

		if (!cookedMesh.FinishMeshBuild())
		{
			ALERT(at_error, "failed to build cooked mesh from %s\n", pTouch->GetModel());
			tr->allsolid = false;
			return;
		}
		else 
		{
			if (!presentInCache) {
				cookedMesh.SaveToCacheFile();
			}
			cookedMesh.FreeMeshBuild();
		}
	}

	mmesh_t *pMesh;
	areanode_t *pHeadNode;
	int32_t meshBody, meshSkin;

	if (mod->type == mod_studio && FBitSet(gpGlobals->trace_flags, FTRACE_MATERIAL_TRACE))
	{
		CMeshDesc &originalMesh = meshDescFactory.CreateObject(pTouch->pev->modelindex, pTouch->pev->body, pTouch->pev->skin, clipfile::GeometryType::Original);
		if (!originalMesh.GetMesh())
		{
			originalMesh.StudioConstructMesh();
			if (!originalMesh.GetMesh()) {
				ALERT(at_error, "failed to build original mesh from %s\n", pTouch->GetModel());
			}
		}

		meshBody = originalMesh.GetBody();
		meshSkin = originalMesh.GetSkin();
		pMesh = originalMesh.GetMesh();
		pHeadNode = originalMesh.GetHeadNode();
	} 
	else
	{
		meshBody = cookedMesh.GetBody();
		meshSkin = cookedMesh.GetSkin();
		pMesh = cookedMesh.GetMesh();
		pHeadNode = cookedMesh.GetHeadNode();
	}

	TraceMesh trm;
	trm.SetTraceMesh(pMesh, pHeadNode, pTouch->pev->modelindex, meshBody, meshSkin);
	trm.SetMeshOrientation(pTouch->pev->origin, pTouch->pev->angles, pTouch->GetScale()); 
	trm.SetupTrace(start, mins, maxs, end, tr);

	if (trm.DoTrace())
	{
		if( tr->fraction < 1.0f || tr->startsolid )
			tr->ent = pTouch->edict();
		tr->materialHash = COM_GetMaterialHash(trm.GetLastHitSurface());
	}
}

void CPhysicPhysX :: SweepEntity( CBaseEntity *pEntity, const Vector &start, const Vector &end, TraceResult *tr )
{
	// make trace default
	memset( tr, 0, sizeof( *tr ));
	tr->flFraction = 1.0f;
	tr->vecEndPos = end;

	PxActor *pActor = ActorFromEntity( pEntity );
	if (!pActor)
		return;

	PxRigidActor *pRigidActor = pActor->is<PxRigidActor>();
	if (!pRigidActor || pRigidActor->getNbShapes() <= 0 || pEntity->pev->solid == SOLID_NOT)
		return; // only dynamic solid objects can be traced

	// test for stuck entity into another
	if (start == end)
	{
		Vector triangle[3], dirs[3];
		PxTransform globalPose = pRigidActor->getGlobalPose();
		DecomposedShape shape;
		if (!shape.Triangulate(pRigidActor)) {
			return; // failed to triangulate
		}

		const auto &indexBuffer = shape.GetIndexBuffer();
		const auto &vertexBuffer = shape.GetVertexBuffer();
		for (size_t i = 0; i < shape.GetTrianglesCount(); i++)
		{
			uint32_t i0 = indexBuffer[3 * i];
			uint32_t i1 = indexBuffer[3 * i + 1];
			uint32_t i2 = indexBuffer[3 * i + 2];
			vec3_t v0 = vertexBuffer[i0];
			vec3_t v1 = vertexBuffer[i1];
			vec3_t v2 = vertexBuffer[i2];

			// transform triangles from local to world space
			triangle[0] = globalPose.transform(v0);
			triangle[1] = globalPose.transform(v1);
			triangle[2] = globalPose.transform(v2);

			for (size_t j = 0; j < 3; j++)
			{
				dirs[j] = globalPose.p - triangle[j];
				triangle[j] += dirs[j] * -2.0f;
				UTIL_TraceLine(triangle[j], triangle[j], ignore_monsters, pEntity->edict(), tr);
				if (tr->fStartSolid) 
					return;	// one of points in solid
			}
		}
		return;
	}

	// compute motion
	Vector vecDir = end - start;
	float flLength = vecDir.Length();
	vecDir = vecDir.Normalize();

	// setup trace box
	PxBoxGeometry testBox;
	PxTransform initialPose = pRigidActor->getGlobalPose();
	initialPose.p = pEntity->Center(); // does we really need to do this?
	testBox.halfExtents = pEntity->pev->size * k_PaddingFactor;

	// make a linear sweep through the world
	// we need to disable collision here to avoid touching same actor as we trying to sweep
	PxSweepBuffer sweepResult;
	bool hitOccured = m_pScene->sweep(testBox, initialPose, vecDir, flLength, sweepResult, PxHitFlag::eNORMAL);

	if (!hitOccured || sweepResult.getNbAnyHits() < 1)
		return; // no intersection

	const PxSweepHit &hit = sweepResult.getAnyHit(0);
	if (hit.distance > flLength || !hit.actor)
		return; // hit missed

	// compute fraction
	tr->flFraction = (hit.distance / flLength);
	tr->flFraction = bound( 0.0f, tr->flFraction, 1.0f );
	VectorLerp( start, tr->flFraction, end, tr->vecEndPos );

	CBaseEntity *pHit = EntityFromActor( hit.actor );
	if (pHit) {
		tr->pHit = pHit->edict();
	}

	tr->vecPlaneNormal = hit.normal;
	tr->flPlaneDist = DotProduct( tr->vecEndPos, tr->vecPlaneNormal );
	float flDot = DotProduct( vecDir, tr->vecPlaneNormal );
	float moveDot = Q_round( flDot, 0.1f );

	// FIXME: this is incorrect. Find a better method?
	if(( tr->flFraction < 0.1f ) && ( moveDot < 0.0f ))
		tr->fAllSolid = true;
}

#endif // USE_PHYSICS_ENGINE

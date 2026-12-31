/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   This source code contains proprietary and confidential information of
*   Valve LLC and its suppliers.  Access to this code is restricted to
*   persons who have executed a written SDK license with Valve.  Any access,
*   use or distribution of this code by or to any unlicensed person is illegal.
*
****/
#include	"extdll.h"
#include	"util.h"
#include	"cbase.h"
#include "entity_templates.h"
#include	"monsters.h"
#include	"schedule.h"
#include	"talkmonster.h"
#include "key_reader.h"
#include	"nodes.h"
#include	"defaultai.h"
#include	"scriptevent.h"
#include	"scripted_sequence.h"
#include	"soundent.h"
#include	"animation.h"
#include "ai_hybrid.h"
#include "follow_trail.h"
#include "ai_utility.h"

extern cvar_t ai_hybrid_debug;
#include "team.h"
#include "pose_borrow.h"
#include "player.h"
#include "gamerules.h"

//=========================================================
// Talking monster base class
// Used for scientists and barneys
//=========================================================
float	CTalkMonster::g_talkWaitTime = 0;		// time delay until it's ok to speak: used so that two NPCs don't talk at once

// NOTE: m_voicePitch & m_szGrp should be fixed up by precache each save/restore

BEGIN_DATADESC( CTalkMonster )
	DEFINE_FIELD( m_iTrailNext, FIELD_INTEGER ),
	DEFINE_FIELD( m_bTrailDucked, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bCoverDucked, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_iszTeamName, FIELD_STRING ),
	DEFINE_FIELD( m_iOrder, FIELD_INTEGER ),
	DEFINE_FIELD( m_vecOrder, FIELD_POSITION_VECTOR ),
	DEFINE_FIELD( m_bOrderDucked, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bSummoned, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_flNextWoundCover, FIELD_TIME ),
	DEFINE_FIELD( m_iTeammate, FIELD_INTEGER ),
	DEFINE_FIELD( m_bJoined, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bVisiting, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bDown, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bRising, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_flDownUntil, FIELD_TIME ),
	DEFINE_FUNCTION( DownThink ),
	DEFINE_FIELD( m_flStandView, FIELD_FLOAT ),
	DEFINE_KEYFIELD( m_iFollowPolicy, FIELD_INTEGER, "followage_policy" ),
	DEFINE_KEYFIELD( m_iFollowFailPolicy, FIELD_INTEGER, "followfailpolicy" ),
	DEFINE_FIELD( m_bitsSaid, FIELD_INTEGER ),
	DEFINE_FIELD( m_nSpeak, FIELD_INTEGER ),
	DEFINE_FIELD( m_useTime, FIELD_TIME ),
	DEFINE_KEYFIELD( m_iszUse, FIELD_STRING, "UseSentence" ),
	DEFINE_KEYFIELD( m_iszUnUse, FIELD_STRING, "UnUseSentence" ),
	DEFINE_KEYFIELD( m_iszDecline, FIELD_STRING, "RefusalSentence" ), //LRC
	DEFINE_KEYFIELD( m_iszSpeakAs, FIELD_STRING, "SpeakAs" ), //LRC
	DEFINE_KEYFIELD( m_iTolerance, FIELD_SHORT, "tolerance" ),
	DEFINE_KEYFIELD( m_iAlertFriends, FIELD_INTEGER, "alert_friends" ),
	DEFINE_KEYFIELD( m_iAlertable, FIELD_INTEGER, "alertable_by_friends" ),
	DEFINE_KEYFIELD( m_iCustomPitch, FIELD_INTEGER, "voicepitch" ),
	DEFINE_KEYFIELD( m_bPreProvoked, FIELD_BOOLEAN, "suspicious" ),
	DEFINE_FIELD( m_cPlayerHits, FIELD_SHORT ),
	DEFINE_FIELD( m_flLastPlayerHit, FIELD_TIME ),
	DEFINE_FIELD( m_flLastSaidSmelled, FIELD_TIME ),
	DEFINE_FIELD( m_flStopTalkTime, FIELD_TIME ),
	DEFINE_FIELD( m_hTalkTarget, FIELD_EHANDLE ),
	DEFINE_FUNCTION( FollowerUse ),
END_DATADESC()

// array of friend names
char *CTalkMonster::m_szFriends[TLK_CFRIENDS] = 
{
	"monster_barney",
	"monster_scientist",
	"monster_sitting_scientist",
	"monster_generic",
};


//=========================================================
// AI Schedules Specific to talking monsters
//=========================================================

Task_t	tlIdleResponse[] =
{
	{ TASK_SET_ACTIVITY,	(float)ACT_IDLE	},// Stop and listen
	{ TASK_WAIT,			(float)0.5		},// Wait until sure it's me they are talking to
	{ TASK_TLK_EYECONTACT,	(float)0		},// Wait until speaker is done
	{ TASK_TLK_RESPOND,		(float)0		},// Wait and then say my response
	{ TASK_TLK_IDEALYAW,	(float)0		},// look at who I'm talking to
	{ TASK_FACE_IDEAL,		(float)0		}, 
	{ TASK_SET_ACTIVITY,	(float)ACT_SIGNAL3	},
	{ TASK_TLK_EYECONTACT,	(float)0		},// Wait until speaker is done
};

Schedule_t	slIdleResponse[] =
{
	{ 
		tlIdleResponse,
		ARRAYSIZE ( tlIdleResponse ), 
		bits_COND_NEW_ENEMY		|
		bits_COND_LIGHT_DAMAGE	|
		bits_COND_HEAVY_DAMAGE,
		0,
		"Idle Response"

	},
};

Task_t	tlIdleSpeak[] =
{
	{ TASK_TLK_SPEAK,		(float)0		},// question or remark
	{ TASK_TLK_IDEALYAW,	(float)0		},// look at who I'm talking to
	{ TASK_FACE_IDEAL,		(float)0		}, 
	{ TASK_SET_ACTIVITY,	(float)ACT_SIGNAL3	},
	{ TASK_TLK_EYECONTACT,	(float)0		},
	{ TASK_WAIT_RANDOM,		(float)0.5		},
};

Schedule_t	slIdleSpeak[] =
{
	{ 
		tlIdleSpeak,
		ARRAYSIZE ( tlIdleSpeak ), 
		bits_COND_NEW_ENEMY		|
		bits_COND_CLIENT_PUSH	|
		bits_COND_LIGHT_DAMAGE	|
		bits_COND_HEAVY_DAMAGE,
		0,
		"Idle Speak"
	},
};

Task_t	tlIdleSpeakWait[] =
{
	{ TASK_SET_ACTIVITY,	(float)ACT_SIGNAL3	},// Stop and talk
	{ TASK_TLK_SPEAK,		(float)0		},// question or remark
	{ TASK_TLK_EYECONTACT,	(float)0		},// 
	{ TASK_WAIT,			(float)2		},// wait - used when sci is in 'use' mode to keep head turned
};

Schedule_t	slIdleSpeakWait[] =
{
	{ 
		tlIdleSpeakWait,
		ARRAYSIZE ( tlIdleSpeakWait ), 
		bits_COND_NEW_ENEMY		|
		bits_COND_CLIENT_PUSH	|
		bits_COND_LIGHT_DAMAGE	|
		bits_COND_HEAVY_DAMAGE,
		0,
		"Idle Speak Wait"
	},
};

Task_t	tlIdleHello[] =
{
	{ TASK_SET_ACTIVITY,	(float)ACT_SIGNAL3	},// Stop and talk
	{ TASK_TLK_HELLO,		(float)0		},// Try to say hello to player
	{ TASK_TLK_EYECONTACT,	(float)0		},
	{ TASK_WAIT,			(float)0.5		},// wait a bit
	{ TASK_TLK_HELLO,		(float)0		},// Try to say hello to player
	{ TASK_TLK_EYECONTACT,	(float)0		},
	{ TASK_WAIT,			(float)0.5		},// wait a bit
	{ TASK_TLK_HELLO,		(float)0		},// Try to say hello to player
	{ TASK_TLK_EYECONTACT,	(float)0		},
	{ TASK_WAIT,			(float)0.5		},// wait a bit
	{ TASK_TLK_HELLO,		(float)0		},// Try to say hello to player
	{ TASK_TLK_EYECONTACT,	(float)0		},
	{ TASK_WAIT,			(float)0.5		},// wait a bit

};

Schedule_t	slIdleHello[] =
{
	{ 
		tlIdleHello,
		ARRAYSIZE ( tlIdleHello ), 
		bits_COND_NEW_ENEMY		|
		bits_COND_CLIENT_PUSH	|
		bits_COND_LIGHT_DAMAGE	|
		bits_COND_HEAVY_DAMAGE	|
		bits_COND_HEAR_SOUND	|
		bits_COND_PROVOKED,

		bits_SOUND_COMBAT,
		"Idle Hello"
	},
};

Task_t	tlIdleStopShooting[] =
{
	{ TASK_TLK_STOPSHOOTING,	(float)0		},// tell player to stop shooting friend
	// { TASK_TLK_EYECONTACT,		(float)0		},// look at the player
};

Schedule_t	slIdleStopShooting[] =
{
	{ 
		tlIdleStopShooting,
		ARRAYSIZE ( tlIdleStopShooting ), 
		bits_COND_NEW_ENEMY		|
		bits_COND_LIGHT_DAMAGE	|
		bits_COND_HEAVY_DAMAGE	|
		bits_COND_HEAR_SOUND,
		0,
		"Idle Stop Shooting"
	},
};

Task_t	tlMoveAway[] =
{
	{ TASK_SET_FAIL_SCHEDULE,		(float)SCHED_MOVE_AWAY_FAIL },
	{ TASK_STORE_LASTPOSITION,		(float)0		},
	{ TASK_MOVE_AWAY_PATH,			(float)100		},
	{ TASK_WALK_PATH_FOR_UNITS,		(float)100		},
	{ TASK_STOP_MOVING,				(float)0		},
	{ TASK_FACE_PLAYER,				(float)0.5 },
};

Schedule_t	slMoveAway[] =
{
	{
		tlMoveAway,
		ARRAYSIZE ( tlMoveAway ),
		0,
		0,
		"MoveAway"
	},
};


Task_t	tlMoveAwayFail[] =
{
	{ TASK_STOP_MOVING,				(float)0		},
	{ TASK_FACE_PLAYER,				(float)0.5		},
};

Schedule_t	slMoveAwayFail[] =
{
	{
		tlMoveAwayFail,
		ARRAYSIZE ( tlMoveAwayFail ),
		0,
		0,
		"MoveAwayFail"
	},
};



Task_t	tlMoveAwayFollow[] =
{
	{ TASK_SET_FAIL_SCHEDULE,		(float)SCHED_TARGET_FACE },
	{ TASK_STORE_LASTPOSITION,		(float)0		},
	{ TASK_MOVE_AWAY_PATH,			(float)100				},
	{ TASK_WALK_PATH_FOR_UNITS,		(float)100		},
	{ TASK_STOP_MOVING,				(float)0		},
	{ TASK_SET_SCHEDULE,			(float)SCHED_TARGET_FACE },
};

Schedule_t	slMoveAwayFollow[] =
{
	{
		tlMoveAwayFollow,
		ARRAYSIZE ( tlMoveAwayFollow ),
		0,
		0,
		"MoveAwayFollow"
	},
};

Task_t	tlTlkIdleWatchClient[] =
{
	{ TASK_STOP_MOVING,			0				},
	{ TASK_SET_ACTIVITY,		(float)ACT_IDLE	},
	{ TASK_TLK_LOOK_AT_CLIENT,	(float)6		},
};

Task_t	tlTlkIdleWatchClientStare[] =
{
	{ TASK_STOP_MOVING,			0				},
	{ TASK_SET_ACTIVITY,		(float)ACT_IDLE	},
	{ TASK_TLK_CLIENT_STARE,	(float)6		},
	{ TASK_TLK_STARE,			(float)0		},
	{ TASK_TLK_IDEALYAW,		(float)0		},// look at who I'm talking to
	{ TASK_FACE_IDEAL,			(float)0		}, 
	{ TASK_SET_ACTIVITY,		(float)ACT_SIGNAL3	},
	{ TASK_TLK_EYECONTACT,		(float)0		},
};

Schedule_t	slTlkIdleWatchClient[] =
{
	{ 
		tlTlkIdleWatchClient,
		ARRAYSIZE ( tlTlkIdleWatchClient ), 
		bits_COND_NEW_ENEMY		|
		bits_COND_LIGHT_DAMAGE	|
		bits_COND_HEAVY_DAMAGE	|
		bits_COND_HEAR_SOUND	|
		bits_COND_SMELL			|
		bits_COND_CLIENT_PUSH	|
		bits_COND_CLIENT_UNSEEN	|
		bits_COND_PROVOKED,

		bits_SOUND_COMBAT		|// sound flags - change these, and you'll break the talking code.
		//bits_SOUND_PLAYER		|
		//bits_SOUND_WORLD		|
		
		bits_SOUND_DANGER		|
		bits_SOUND_MEAT			|// scents
		bits_SOUND_CARCASS		|
		bits_SOUND_GARBAGE,
		"TlkIdleWatchClient"
	},

	{ 
		tlTlkIdleWatchClientStare,
		ARRAYSIZE ( tlTlkIdleWatchClientStare ), 
		bits_COND_NEW_ENEMY		|
		bits_COND_LIGHT_DAMAGE	|
		bits_COND_HEAVY_DAMAGE	|
		bits_COND_HEAR_SOUND	|
		bits_COND_SMELL			|
		bits_COND_CLIENT_PUSH	|
		bits_COND_CLIENT_UNSEEN	|
		bits_COND_PROVOKED,

		bits_SOUND_COMBAT		|// sound flags - change these, and you'll break the talking code.
		//bits_SOUND_PLAYER		|
		//bits_SOUND_WORLD		|
		
		bits_SOUND_DANGER		|
		bits_SOUND_MEAT			|// scents
		bits_SOUND_CARCASS		|
		bits_SOUND_GARBAGE,
		"TlkIdleWatchClientStare"
	},
};


Task_t	tlTlkIdleEyecontact[] =
{
	{ TASK_TLK_IDEALYAW,	(float)0		},// look at who I'm talking to
	{ TASK_FACE_IDEAL,		(float)0		}, 
	{ TASK_SET_ACTIVITY,	(float)ACT_SIGNAL3	},
	{ TASK_TLK_EYECONTACT,	(float)0		},// Wait until speaker is done
};

Schedule_t	slTlkIdleEyecontact[] =
{
	{ 
		tlTlkIdleEyecontact,
		ARRAYSIZE ( tlTlkIdleEyecontact ), 
		bits_COND_NEW_ENEMY		|
		bits_COND_CLIENT_PUSH	|
		bits_COND_LIGHT_DAMAGE	|
		bits_COND_HEAVY_DAMAGE,
		0,
		"TlkIdleEyecontact"
	},
};


// to the path node nearest to the one it follows, when the direct way failed
static Task_t tlFollowNearestNode[] =
{
	{ TASK_STOP_MOVING,					(float)0 },
	{ TASK_GET_PATH_TO_LASTPOSITION,	(float)0 },
	{ TASK_RUN_PATH,					(float)0 },
	{ TASK_WAIT_FOR_MOVEMENT,			(float)0 },
};

static Schedule_t slFollowNearestNode[] =
{
	{
		tlFollowNearestNode,
		ARRAYSIZE( tlFollowNearestNode ),
		bits_COND_NEW_ENEMY | bits_COND_LIGHT_DAMAGE | bits_COND_HEAVY_DAMAGE | bits_COND_HEAR_SOUND,
		bits_SOUND_DANGER,
		"FollowNearestNode"
	},
};

static Task_t tlFollowTrail[] =
{
	{ TASK_STOP_MOVING,					(float)0 },
	{ TASK_TLK_FOLLOW_TRAIL,			(float)0 },
};

static Schedule_t slFollowTrail[] =
{
	{
		tlFollowTrail,
		ARRAYSIZE( tlFollowTrail ),
		bits_COND_NEW_ENEMY | bits_COND_HEAVY_DAMAGE,
		0,
		"FollowTrail"
	},
};

DEFINE_CUSTOM_SCHEDULES( CTalkMonster )
{
	slIdleResponse,
	slIdleSpeak,
	slIdleHello,
	slIdleSpeakWait,
	slIdleStopShooting,
	slMoveAway,
	slMoveAwayFollow,
	slMoveAwayFail,
	slTlkIdleWatchClient,
	&slTlkIdleWatchClient[ 1 ],
	slTlkIdleEyecontact,
	slFollowNearestNode,
	slFollowTrail,
};

IMPLEMENT_CUSTOM_SCHEDULES( CTalkMonster, CBaseMonster );


// the one to look at, of several players
static CBaseEntity *NearestPlayer( const Vector &origin )
{
	CBaseEntity *nearest = NULL;
	float best = 0.0f;
	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBaseEntity *player = UTIL_PlayerByIndex( i );
		const float distance = player ? ( player->GetAbsOrigin() - origin ).Length() : 0.0f;
		if( player && ( !nearest || distance < best ))
		{
			nearest = player;
			best = distance;
		}
	}
	return nearest;
}

void CTalkMonster :: SetActivity ( Activity newActivity )
{
	if (newActivity == ACT_IDLE && IsTalking() )
		newActivity = ACT_SIGNAL3;
	
	if ( newActivity == ACT_SIGNAL3 && (LookupActivity ( ACT_SIGNAL3 ) == ACTIVITY_NOT_AVAILABLE))
		newActivity = ACT_IDLE;

	CBaseMonster::SetActivity( newActivity );
}


void CTalkMonster :: StartTask( Task_t *pTask )
{
	switch ( pTask->iTask )
	{
		case TASK_TLK_FOLLOW_TRAIL:
			break;
	case TASK_TLK_SPEAK:
		// ask question or make statement
		FIdleSpeak();
		TaskComplete();
		break;

	case TASK_TLK_RESPOND:
		// respond to question
		IdleRespond();
		TaskComplete();
		break;

	case TASK_TLK_HELLO:
		// greet player
		FIdleHello();
		TaskComplete();
		break;
	

	case TASK_TLK_STARE:
		// let the player know I know he's staring at me.
		FIdleStare();
		TaskComplete();
		break;

	case TASK_FACE_PLAYER:
	case TASK_TLK_LOOK_AT_CLIENT:
	case TASK_TLK_CLIENT_STARE:
		// track head to the client for a while.
		m_flWaitFinished = gpGlobals->time + pTask->flData;
		break;

	case TASK_TLK_EYECONTACT:
		break;

	case TASK_TLK_IDEALYAW:
		if (m_hTalkTarget != NULL)
		{
			pev->yaw_speed = 60;
			float yaw = VecToYaw(m_hTalkTarget->GetAbsOrigin() - GetAbsOrigin()) - GetAbsAngles().y;

			if (yaw > 180) yaw -= 360;
			if (yaw < -180) yaw += 360;

			if (yaw < 0)
			{
				pev->ideal_yaw = Q_min( yaw + 45, 0 ) + GetAbsAngles().y;
			}
			else
			{
				pev->ideal_yaw = Q_max( yaw - 45, 0 ) + GetAbsAngles().y;
			}
		}
		TaskComplete();
		break;

	case TASK_TLK_HEADRESET:
		// reset head position after looking at something
		m_hTalkTarget = NULL;
		TaskComplete();
		break;

	case TASK_TLK_STOPSHOOTING:
		// tell player to stop shooting
		PlaySentence( m_szGrp[TLK_NOSHOOT], RANDOM_FLOAT(2.8, 3.2), VOL_NORM, ATTN_NORM );
		TaskComplete();
		break;

	case TASK_CANT_FOLLOW:
		StopFollowing( FALSE );
		PlaySentence( m_szGrp[TLK_STOP], RANDOM_FLOAT(2, 2.5), VOL_NORM, ATTN_NORM );
		TaskComplete();
		break;

	case TASK_PLAY_SCRIPT:
		if ( !m_pCine || !FBitSet( m_pCine->pev->spawnflags, SF_SCRIPT_DONT_RESET_HEAD ))
			m_hTalkTarget = NULL;
		CBaseMonster::StartTask( pTask );
		break;

	case TASK_WALK_PATH_FOR_UNITS:
		m_movementActivity = ACT_WALK;
		break;

	case TASK_MOVE_AWAY_PATH:
		{
			Vector dir = GetAbsAngles();
			dir.y = pev->ideal_yaw + 180;
			Vector move;

			UTIL_MakeVectorsPrivate( dir, move, NULL, NULL );
			dir = GetAbsOrigin() + move * pTask->flData;

			if ( MoveToLocation( ACT_WALK, 2, dir ) )
			{
				TaskComplete();
			}
			else if ( FindCover( GetAbsOrigin(), pev->view_ofs, 0, CoverRadius() ) )
			{
				// then try for plain ole cover
				m_flMoveWaitFinished = gpGlobals->time + 2;
				TaskComplete();
			}
			else
			{
				// nowhere to go?
				TaskFail();
			}
		}
		break;

	default:
		CBaseMonster::StartTask( pTask );
	}
}


void CTalkMonster :: RunTask( Task_t *pTask )
{
	switch( pTask->iTask )
	{
	case TASK_TLK_FOLLOW_TRAIL:
		RunTrail();
		break;
	case TASK_TLK_CLIENT_STARE:
	case TASK_TLK_LOOK_AT_CLIENT:

		CBaseEntity *pPlayer;

		// track head to the client for a while.
		if ( m_MonsterState == MONSTERSTATE_IDLE && !IsMoving() && !IsTalking())
		{
			// Get edict for one player
			pPlayer = NearestPlayer( GetAbsOrigin( ));

			if ( pPlayer )
			{
				IdleHeadTurn( pPlayer->GetAbsOrigin() );
			}
		}
		else
		{
			// started moving or talking
			TaskFail();
			return;
		}

		if ( pTask->iTask == TASK_TLK_CLIENT_STARE )
		{
			if ( !pPlayer )
			{
				TaskFail();
				return;
			}

			// fail out if the player looks away or moves away.
			if ( ( pPlayer->GetAbsOrigin() - GetAbsOrigin() ).Length2D() > TLK_STARE_DIST )
			{
				// player moved away.
				TaskFail();
			}

			UTIL_MakeVectors( pPlayer->GetAbsAngles() );
			if ( UTIL_DotPoints( pPlayer->GetAbsOrigin(), GetAbsOrigin(), gpGlobals->v_forward ) < m_flFieldOfView )
			{
				// player looked away
				TaskFail();
			}
		}

		if ( gpGlobals->time > m_flWaitFinished )
		{
			TaskComplete();
		}
		break;

	case TASK_FACE_PLAYER:
		{
			// Get edict for one player
			CBaseEntity *pPlayer = NearestPlayer( GetAbsOrigin( ));

			if ( pPlayer )
			{
				MakeIdealYaw ( pPlayer->GetAbsOrigin() );
				ChangeYaw ( pev->yaw_speed );
				IdleHeadTurn( pPlayer->GetAbsOrigin() );
				if ( gpGlobals->time > m_flWaitFinished && FlYawDiff() < 10 )
				{
					TaskComplete();
				}
			}
			else
			{
				TaskFail();
			}
		}
		break;

	case TASK_TLK_EYECONTACT:
		if (!IsMoving() && IsTalking() && m_hTalkTarget != NULL)
		{
			// ALERT( at_console, "waiting %f\n", m_flStopTalkTime - gpGlobals->time );
			IdleHeadTurn( m_hTalkTarget->GetAbsOrigin() );
		}
		else
		{
			TaskComplete();
		}
		break;

	case TASK_WALK_PATH_FOR_UNITS:
		{
			float distance;

			distance = (m_vecLastPosition - GetAbsOrigin()).Length2D();

			// Walk path until far enough away
			if ( distance > pTask->flData || MovementIsComplete() )
			{
				TaskComplete();
				RouteClear();		// Stop moving
			}
		}
		break;
	case TASK_WAIT_FOR_MOVEMENT:
		if (IsTalking() && m_hTalkTarget != NULL)
		{
			// ALERT(at_console, "walking, talking\n");
			IdleHeadTurn( m_hTalkTarget->GetAbsOrigin() );
		}
		else
		{
			IdleHeadTurn( GetAbsOrigin() );
			// override so that during walk, a scientist may talk and greet player
			FIdleHello();
			if (RANDOM_LONG(0,m_nSpeak * 20) == 0)
			{
				FIdleSpeak();
			}
		}

		CBaseMonster::RunTask( pTask );
		if (TaskIsComplete())
			IdleHeadTurn( GetAbsOrigin() );
		break;

	default:
		if (IsTalking() && m_hTalkTarget != NULL)
		{
			IdleHeadTurn( m_hTalkTarget->GetAbsOrigin() );
		}
		else
		{
			SetBoneController( 0, 0 );
		}
		CBaseMonster::RunTask( pTask );
	}
}


void CTalkMonster :: Killed( entvars_t *pevAttacker, int iGib )
{
	if( pev->deadflag == DEAD_NO && IsTeammate() && AI_Setting( AI_EXT_FAIL ))
		Team_Failed( this );

	// If a client killed me (unless I was already Barnacle'd), make everyone else mad/afraid of him
	if ( (pevAttacker->flags & FL_CLIENT) && m_MonsterState != MONSTERSTATE_PRONE )
	{
		// by default also a monster which forgives everything is missed by its friends
		const bool fighting = m_hEnemy != NULL && !m_hEnemy->IsPlayer();
		if( m_iAlertFriends != 3 && !( m_iAlertFriends == 2 && fighting ) && !( m_iAlertFriends == 0 && m_iTolerance >= 6 ))
			AlertFriends();
		LimitFollowers( CBaseEntity::Instance(pevAttacker), 0 );
	}

	m_hTargetEnt = NULL;
	// Don't finish that sentence
	StopTalking();
	SetUse( NULL );
	CSquadMonster::Killed( pevAttacker, iGib );
}



CBaseEntity	*CTalkMonster::EnumFriends( CBaseEntity *pPrevious, int listNumber, BOOL bTrace )
{
	CBaseEntity *pFriend = pPrevious;
	TraceResult tr;
	Vector vecCheck;

	const char *pszFriend = FriendName( listNumber );
	if ( !pszFriend )
		return NULL;
	while ((pFriend = UTIL_FindEntityByClassname( pFriend, pszFriend )))
	{
		if (pFriend == this || !pFriend->IsAlive())
			// don't talk to self or dead people
			continue;
		if ( bTrace )
		{
			vecCheck = pFriend->GetAbsOrigin();
			vecCheck.z = pFriend->pev->absmax.z;

			UTIL_TraceLine( GetAbsOrigin(), vecCheck, ignore_monsters, ENT(pev), &tr);
		}
		else
			tr.flFraction = 1.0;

		if (tr.flFraction == 1.0)
		{
			return pFriend;
		}
	}

	return NULL;
}


void CTalkMonster::AlertFriends( void )
{
	CBaseEntity *pFriend = NULL;
	int i;

	// for each friend in this bsp...
	for ( i = 0; i < TLK_CFRIENDS; i++ )
	{
		while ((pFriend = EnumFriends( pFriend, i, TRUE )))
		{
			CBaseMonster *pMonster = pFriend->MyMonsterPointer();
			CTalkMonster *pTalk = pMonster->MyTalkMonsterPointer();
			const bool alertable = !pTalk || pTalk->m_iAlertable == 1 || ( pTalk->m_iAlertable == 0 && pTalk->m_iTolerance < 5 );

			if ( pMonster->IsAlive() && alertable )
			{
				// don't provoke a friend that's playing a death animation. They're a goner
				pMonster->m_afMemory |= bits_MEMORY_PROVOKED;
			}
		}
	}
}



void CTalkMonster::ShutUpFriends( void )
{
	CBaseEntity *pFriend = NULL;
	int i;

	// for each friend in this bsp...
	for ( i = 0; i < TLK_CFRIENDS; i++ )
	{
		while ((pFriend = EnumFriends( pFriend, i, TRUE )))
		{
			CBaseMonster *pMonster = pFriend->MyMonsterPointer();
			if ( pMonster )
			{
				pMonster->SentenceStop();
			}
		}
	}
}


// UNDONE: Keep a follow time in each follower, make a list of followers in this function and do LRU
// UNDONE: Check this in Restore to keep restored monsters from joining a full list of followers
void CTalkMonster::LimitFollowers( CBaseEntity *pPlayer, int maxFollowers )
{
	CBaseEntity *pFriend = NULL;
	int i, count;

	count = 0;
	// for each friend in this bsp...
	for ( i = 0; i < TLK_CFRIENDS; i++ )
	{
		while ((pFriend = EnumFriends( pFriend, i, FALSE )))
		{
			CBaseMonster *pMonster = pFriend->MyMonsterPointer();
			if ( pMonster )
			{
				if ( pMonster->m_hTargetEnt == pPlayer && !pMonster->m_pCine )
				{
					count++;
					if ( count > maxFollowers )
						pMonster->StopFollowing( TRUE );
				}
			}
		}
	}
}


float CTalkMonster::TargetDistance( void )
{
	// If we lose the player, or he dies, return a really large distance
	if ( m_hTargetEnt == NULL || !m_hTargetEnt->IsAlive() )
		return 1e6;

	return (m_hTargetEnt->GetAbsOrigin() - GetAbsOrigin()).Length();
}


//=========================================================
// HandleAnimEvent - catches the monster-specific messages
// that occur when tagged animation frames are played.
//=========================================================
void CTalkMonster :: HandleAnimEvent( MonsterEvent_t *pEvent )
{
	switch( pEvent->event )
	{		
	case SCRIPT_EVENT_SENTENCE_RND1:		// Play a named sentence group 25% of the time
		if (RANDOM_LONG(0,99) < 75)
			break;
		// fall through...
	case SCRIPT_EVENT_SENTENCE:				// Play a named sentence group
		ShutUpFriends();
		PlaySentence( pEvent->options, RANDOM_FLOAT(2.8, 3.4), VOL_NORM, ATTN_IDLE );
		//ALERT(at_console, "script event speak\n");
		break;

	default:
		CBaseMonster::HandleAnimEvent( pEvent );
		break;
	}
}

// monsters derived from ctalkmonster should call this in precache()

void CTalkMonster :: TalkInit( void )
{
	// every new talking monster must reset this global, otherwise
	// when a level is loaded, nobody will talk (time is reset to 0)

	CTalkMonster::g_talkWaitTime = 0;

	if (m_iszSpeakAs) //LRC: changing voice groups for monsters
	{
		const std::string speaker = std::string( STRING( m_iszSpeakAs )) + "_";
		const auto group = [&speaker]( const char *name ) { return STRING( ALLOC_STRING(( speaker + name ).c_str( ))); };

		//LRC - this is pretty dodgy; test with save/restore.
		m_szGrp[TLK_ANSWER] = group( "ANSWER" );
		m_szGrp[TLK_QUESTION] = group( "QUESTION" );
		m_szGrp[TLK_IDLE] = group( "IDLE" );
		m_szGrp[TLK_STARE] = group( "STARE" );
		m_szGrp[TLK_USE] = group( FBitSet( pev->spawnflags, SF_MONSTER_PREDISASTER ) ? "PFOLLOW" : "OK" );
		m_szGrp[TLK_UNUSE] = group( FBitSet( pev->spawnflags, SF_MONSTER_PREDISASTER ) ? "PWAIT" : "WAIT" );
		m_szGrp[TLK_DECLINE] = group( FBitSet( pev->spawnflags, SF_MONSTER_PREDISASTER ) ? "POK" : "NOTOK" );
		m_szGrp[TLK_STOP] = group( "STOP" );
		m_szGrp[TLK_NOSHOOT] = group( "NOSHOOT" );
		m_szGrp[TLK_HELLO] = group( "HELLO" );
		m_szGrp[TLK_PLHURT1] = group( "PLHURT1" );
		m_szGrp[TLK_PLHURT2] = group( "PLHURT2" );
		m_szGrp[TLK_PLHURT3] = group( "PLHURT3" );
		m_szGrp[TLK_PHELLO] = group( "PHELLO" );
		m_szGrp[TLK_PIDLE] = group( "PIDLE" );
		m_szGrp[TLK_PQUESTION] = group( "PQUESTION" );
		m_szGrp[TLK_SMELL] = group( "SMELL" );
		m_szGrp[TLK_WOUND] = group( "WOUND" );
		m_szGrp[TLK_MORTAL] = group( "MORTAL" );
	}

	m_voicePitch = 100;
}	
//=========================================================
// FindNearestFriend
// Scan for nearest, visible friend. If fPlayer is true, look for
// nearest player
//=========================================================
CBaseEntity *CTalkMonster :: FindNearestFriend(BOOL fPlayer)
{
	CBaseEntity *pFriend = NULL;
	CBaseEntity *pNearest = NULL;
	float range = 10000000.0;
	TraceResult tr;
	Vector vecStart = GetAbsOrigin();
	Vector vecCheck;
	int i;
	const char *pszFriend;
	int cfriends;

	vecStart.z = pev->absmax.z;
	
	if (fPlayer)
		cfriends = 1;
	else
		cfriends = TLK_CFRIENDS;

	// for each type of friend...

	for (i = cfriends-1; i > -1; i--)
	{
		if (fPlayer)
			pszFriend = "player";
		else
			pszFriend = FriendName(i);

		if (!pszFriend)
			continue;

		// for each friend in this bsp...
		while ((pFriend = UTIL_FindEntityByClassname( pFriend, pszFriend )))
		{
			if (pFriend == this || !pFriend->IsAlive())
				// don't talk to self or dead people
				continue;

			CBaseMonster *pMonster = pFriend->MyMonsterPointer();

			// If not a monster for some reason, or in a script, or prone
			if ( !pMonster || pMonster->m_MonsterState == MONSTERSTATE_SCRIPT || pMonster->m_MonsterState == MONSTERSTATE_PRONE )
				continue;

			vecCheck = pFriend->GetAbsOrigin();
			vecCheck.z = pFriend->pev->absmax.z;

			// if closer than previous friend, and in range, see if he's visible

			if (range > (vecStart - vecCheck).Length())
			{
				UTIL_TraceLine(vecStart, vecCheck, ignore_monsters, ENT(pev), &tr);

				if (tr.flFraction == 1.0)
				{
					// visible and in range, this is the new nearest scientist
					if ((vecStart - vecCheck).Length() < TALKRANGE_MIN)
					{
						pNearest = pFriend;
						range = (vecStart - vecCheck).Length();
					}
				}
			}
		}
	}
	return pNearest;
}

int CTalkMonster :: GetVoicePitch( void )
{
	return ( m_iCustomPitch > 0 ? m_iCustomPitch : m_voicePitch ) + RANDOM_LONG(0,3);
}

void CTalkMonster :: StartMonster( void )
{
	CSquadMonster::StartMonster();

	if( m_bPreProvoked )
		Remember( bits_MEMORY_PROVOKED );
}


void CTalkMonster :: Touch( CBaseEntity *pOther )
{
	// Did the player touch me?
	if ( pOther->IsPlayer() )
	{
		// Ignore if pissed at player
		if ( m_afMemory & bits_MEMORY_PROVOKED )
			return;

		// Stay put during speech
		if ( IsTalking() )
			return;

		// Heuristic for determining if the player is pushing me away
		float speed = fabs(pOther->GetAbsVelocity().x) + fabs(pOther->GetAbsVelocity().y);
		if ( speed > 50 && !FBitSet( pev->spawnflags, SF_MONSTER_IGNORE_PUSH ))
		{
			SetConditions( bits_COND_CLIENT_PUSH );
			if ( m_MonsterState != MONSTERSTATE_SCRIPT )
				MakeIdealYaw( pOther->GetAbsOrigin() );
		}
	}
}



//=========================================================
// IdleRespond
// Respond to a previous question
//=========================================================
void CTalkMonster :: IdleRespond( void )
{
	int pitch = GetVoicePitch();
	
	// play response
	const char *answer = m_szGrp[TLK_ANSWER];
	char reply[64];

	// some questions have an answer of their own, e.g. KA_R_BA_QUESTION3_
	reply[0] = '\0';
	if( answer && m_szAsked[0] && strlen( answer ) > 2 && answer[2] == '_' )
		Q_snprintf( reply, sizeof( reply ), "%.2s_R_%s_", answer, m_szAsked );

	m_szAsked[0] = '\0';
	if( reply[0] && SENTENCEG_GetIndex( reply ) >= 0 )
		answer = STRING( ALLOC_STRING( reply ));

	PlaySentence( answer, RANDOM_FLOAT(2.8, 3.2), VOL_NORM, ATTN_IDLE );
}

int CTalkMonster :: FOkToSpeak( void )
{
	// if in the grip of a barnacle, don't speak
	if ( m_MonsterState == MONSTERSTATE_PRONE || m_IdealMonsterState == MONSTERSTATE_PRONE )
	{
		return FALSE;
	}

	// if not alive, certainly don't speak
	if ( pev->deadflag != DEAD_NO )
	{
		return FALSE;
	}

	// if someone else is talking, don't speak
	if (gpGlobals->time <= CTalkMonster::g_talkWaitTime)
		return FALSE;

	if ( pev->spawnflags & SF_MONSTER_GAG )
		return FALSE;

	if ( m_MonsterState == MONSTERSTATE_PRONE )
		return FALSE;

	// if player is not in pvs, don't speak
	if (!IsAlive() || FNullEnt(FIND_CLIENT_IN_PVS(edict())))
		return FALSE;

	// don't talk if you're in combat
	if (m_hEnemy != NULL && FVisible( m_hEnemy ))
		return FALSE;

	return TRUE;
}


int CTalkMonster::CanPlaySentence( BOOL fDisregardState ) 
{ 
	if ( fDisregardState )
		return CBaseMonster::CanPlaySentence( fDisregardState );
	return FOkToSpeak(); 
}

//=========================================================
// FIdleStare
//=========================================================
int CTalkMonster :: FIdleStare( void )
{
	if (!FOkToSpeak())
		return FALSE;

	PlaySentence( m_szGrp[TLK_STARE], RANDOM_FLOAT(5, 7.5), VOL_NORM, ATTN_IDLE );

	m_hTalkTarget = FindNearestFriend( TRUE );
	return TRUE;
}

//=========================================================
// IdleHello
// Try to greet player first time he's seen
//=========================================================
int CTalkMonster :: FIdleHello( void )
{
	if (!FOkToSpeak())
		return FALSE;

	// if this is first time scientist has seen player, greet him
	if (!FBitSet(m_bitsSaid, bit_saidHelloPlayer))
	{
		// get a player
		CBaseEntity *pPlayer = FindNearestFriend(TRUE);

		if (pPlayer)
		{
			if (FInViewCone(pPlayer) && FVisible(pPlayer))
			{
				m_hTalkTarget = pPlayer;

				if (FBitSet(pev->spawnflags, SF_MONSTER_PREDISASTER))
					PlaySentence( m_szGrp[TLK_PHELLO], RANDOM_FLOAT(3, 3.5), VOL_NORM,  ATTN_IDLE );
				else
					PlaySentence( m_szGrp[TLK_HELLO], RANDOM_FLOAT(3, 3.5), VOL_NORM,  ATTN_IDLE );

				SetBits(m_bitsSaid, bit_saidHelloPlayer);
				
				return TRUE;
			}
		}
	}
	return FALSE;
}


// turn head towards supplied origin
void CTalkMonster :: IdleHeadTurn( const Vector &vecFriend )
{
	 // turn head in desired direction only if ent has a turnable head
	if (m_afCapability & bits_CAP_TURN_HEAD)
	{
		if (pev->deadflag != DEAD_NO)
		{
			SetBoneController( 0, 0 );
			return;
		}

		float yaw = VecToYaw(vecFriend - GetAbsOrigin()) - GetAbsAngles().y;

		if (yaw > 180) yaw -= 360;
		if (yaw < -180) yaw += 360;

		// turn towards vector
		SetBoneController( 0, yaw );
	}
}

//=========================================================
// FIdleSpeak
// ask question of nearby friend, or make statement
//=========================================================
int CTalkMonster :: FIdleSpeak ( void )
{ 
	// try to start a conversation, or make statement
	int pitch;
	const char *szIdleGroup;
	const char *szQuestionGroup;
	float duration;

	if (!FOkToSpeak())
		return FALSE;

	// set idle groups based on pre/post disaster
	if (FBitSet(pev->spawnflags, SF_MONSTER_PREDISASTER))
	{
		szIdleGroup = m_szGrp[TLK_PIDLE];
		szQuestionGroup = m_szGrp[TLK_PQUESTION];
		// set global min delay for next conversation
		duration = RANDOM_FLOAT(4.8, 5.2);
	}
	else
	{
		szIdleGroup = m_szGrp[TLK_IDLE];
		szQuestionGroup = m_szGrp[TLK_QUESTION];
		// set global min delay for next conversation
		duration = RANDOM_FLOAT(2.8, 3.2);

	}

	pitch = GetVoicePitch();
		
	// player using this entity is alive and wounded?
	CBaseEntity *pTarget = m_hTargetEnt;

	if ( pTarget != NULL )
	{
		if ( pTarget->IsPlayer() )
		{
			if ( pTarget->IsAlive() )
			{
				m_hTalkTarget = m_hTargetEnt;
				if (!FBitSet(m_bitsSaid, bit_saidDamageHeavy) && 
					(m_hTargetEnt->pev->health <= m_hTargetEnt->pev->max_health / 8))
				{
					//EMIT_SOUND_DYN(ENT(pev), CHAN_VOICE, m_szGrp[TLK_PLHURT3], 1.0, ATTN_IDLE, 0, pitch);
					PlaySentence( m_szGrp[TLK_PLHURT3], duration, VOL_NORM, ATTN_IDLE );
					SetBits(m_bitsSaid, bit_saidDamageHeavy);
					return TRUE;
				}
				else if (!FBitSet(m_bitsSaid, bit_saidDamageMedium) && 
					(m_hTargetEnt->pev->health <= m_hTargetEnt->pev->max_health / 4))
				{
					//EMIT_SOUND_DYN(ENT(pev), CHAN_VOICE, m_szGrp[TLK_PLHURT2], 1.0, ATTN_IDLE, 0, pitch);
					PlaySentence( m_szGrp[TLK_PLHURT2], duration, VOL_NORM, ATTN_IDLE );
					SetBits(m_bitsSaid, bit_saidDamageMedium);
					return TRUE;
				}
				else if (!FBitSet(m_bitsSaid, bit_saidDamageLight) &&
					(m_hTargetEnt->pev->health <= m_hTargetEnt->pev->max_health / 2))
				{
					//EMIT_SOUND_DYN(ENT(pev), CHAN_VOICE, m_szGrp[TLK_PLHURT1], 1.0, ATTN_IDLE, 0, pitch);
					PlaySentence( m_szGrp[TLK_PLHURT1], duration, VOL_NORM, ATTN_IDLE );
					SetBits(m_bitsSaid, bit_saidDamageLight);
					return TRUE;
				}
			}
			else
			{
				//!!!KELLY - here's a cool spot to have the talkmonster talk about the dead player if we want.
				// "Oh dear, Gordon Freeman is dead!" -Scientist
				// "Damn, I can't do this without you." -Barney
			}
		}
	}

	// if there is a friend nearby to speak to, play sentence, set friend's response time, return
	CBaseEntity *pFriend = FindNearestFriend(FALSE);

	if (pFriend && !(pFriend->IsMoving()) && (RANDOM_LONG(0,99) < 75))
	{
		PlaySentence( szQuestionGroup, duration, VOL_NORM, ATTN_IDLE );
		//SENTENCEG_PlayRndSz( ENT(pev), szQuestionGroup, 1.0, ATTN_IDLE, 0, pitch );

		// force friend to answer
		CTalkMonster *pTalkMonster = (CTalkMonster *)pFriend;
		m_hTalkTarget = pFriend;
		pTalkMonster->SetAnswerQuestion( this ); // UNDONE: This is EVIL!!!
		pTalkMonster->m_flStopTalkTime = m_flStopTalkTime;

		m_nSpeak++;
		return TRUE;
	}

	// otherwise, play an idle statement, try to face client when making a statement.
	if ( RANDOM_LONG(0,1) )
	{
		//SENTENCEG_PlayRndSz( ENT(pev), szIdleGroup, 1.0, ATTN_IDLE, 0, pitch );
		CBaseEntity *pFriend = FindNearestFriend(TRUE);

		if ( pFriend )
		{
			m_hTalkTarget = pFriend;
			PlaySentence( szIdleGroup, duration, VOL_NORM, ATTN_IDLE );
			m_nSpeak++;
			return TRUE;
		}
	}

	// didn't speak
	Talk( 0 );
	CTalkMonster::g_talkWaitTime = 0;
	return FALSE;
}

void CTalkMonster::PlayScriptedSentence( const char *pszSentence, float duration, float volume, float attenuation, BOOL bConcurrent, CBaseEntity *pListener )
{
	if ( !bConcurrent )
		ShutUpFriends();

	ClearConditions( bits_COND_CLIENT_PUSH );	// Forget about moving!  I've got something to say!
	m_useTime = gpGlobals->time + duration;
	PlaySentence( pszSentence, duration, volume, attenuation );

	m_hTalkTarget = pListener;
}

void CTalkMonster::PlaySentence( const char *pszSentence, float duration, float volume, float attenuation )
{
	if ( !pszSentence )
		return;

	// a question takes longer than the usual remark, nobody answers into it
	if( pszSentence[0] != '!' && strstr( pszSentence, "_QUESTION" ))
		duration += 1.5f;

	Talk ( duration );

	CTalkMonster::g_talkWaitTime = gpGlobals->time + duration + 2.0;
	m_szSaid[0] = '\0';
	if ( pszSentence[0] == '!' )
		EMIT_SOUND_DYN( edict(), CHAN_VOICE, pszSentence, volume, attenuation, 0, GetVoicePitch());
	else
	{
		const int picked = SENTENCEG_PlayRndSz( edict(), pszSentence, volume, attenuation, 0, GetVoicePitch() );

		if( picked >= 0 )
		{
			Q_snprintf( m_szSaid, sizeof( m_szSaid ), "%s%d", pszSentence, picked );
			ALERT( at_aiconsole, "%s %d says %s\n", GetClassname(), entindex(), m_szSaid );
		}
	}

	// If you say anything, don't greet the player - you may have already spoken to them
	SetBits(m_bitsSaid, bit_saidHelloPlayer);
}

//=========================================================
// Talk - set a timer that tells us when the monster is done
// talking.
//=========================================================
void CTalkMonster :: Talk( float flDuration )
{
	if ( flDuration <= 0 )
	{
		// no duration :( 
		m_flStopTalkTime = gpGlobals->time + 3;
	}
	else
	{
		m_flStopTalkTime = gpGlobals->time + flDuration;
	}
}

// Prepare this talking monster to answer question
void CTalkMonster :: SetAnswerQuestion( CTalkMonster *pSpeaker )
{
	Q_strncpy( m_szAsked, pSpeaker->m_szSaid, sizeof( m_szAsked ));
	// somebody at work does not stop for a chat
	if ( !m_pCine && !IsBuilding( ))
		ChangeSchedule( slIdleResponse );
	m_hTalkTarget = (CBaseMonster *)pSpeaker;
}

// 1: at the first hit, 2: a deliberate hit (default), 3: the second deliberate
// hit, 4: three in quick succession, 5 and 6: never
bool CTalkMonster::PlayerHitProvokes( entvars_t *pevAttacker )
{
	if( m_iTolerance == 1 )
		return true;
	if( m_iTolerance >= 5 )
		return false;

	// deliberate if the player looks at us or has hit before
	const bool deliberate = HasMemory( bits_MEMORY_SUSPICIOUS ) || UTIL_IsFacing( pevAttacker, GetAbsOrigin( ));
	if( m_iTolerance == 4 && gpGlobals->time - m_flLastPlayerHit >= 4.0f )
		m_cPlayerHits = 0;
	const int hits = m_cPlayerHits++;
	m_flLastPlayerHit = gpGlobals->time;

	if( m_iTolerance == 3 )
		return deliberate && hits >= 1;
	if( m_iTolerance == 4 )
		return deliberate && hits >= 2;
	return deliberate;
}

int CTalkMonster :: TakeDamage( entvars_t* pevInflictor, entvars_t* pevAttacker, float flDamage, int bitsDamageType)
{
	if( m_bDown )
	{
		HitWhileDown( flDamage, bitsDamageType );
		return 0;
	}
	// held by a barnacle: the shots of the rescuers do not hit it
	if( m_MonsterState == MONSTERSTATE_PRONE && pevAttacker && Team_Member( this )
		&& (( pevAttacker->flags & FL_CLIENT ) || Team_Member( CBaseEntity::Instance( ENT( pevAttacker )))))
		return 0;
	if( GoDown( flDamage, bitsDamageType ))
		return 0;

	if ( IsAlive() )
	{
		// if player damaged this entity, have other friends talk about it
		if (pevAttacker && m_MonsterState != MONSTERSTATE_PRONE && FBitSet(pevAttacker->flags, FL_CLIENT))
		{
			CBaseEntity *pFriend = FindNearestFriend(FALSE);

			if (pFriend && pFriend->IsAlive())
			{
				// only if not dead or dying!
				CTalkMonster *pTalkMonster = (CTalkMonster *)pFriend;
				pTalkMonster->ChangeSchedule( slIdleStopShooting );
			}
		}
	}
	return CBaseMonster::TakeDamage(pevInflictor, pevAttacker, flDamage, bitsDamageType);
}


void CTalkMonster::AIDuty( void )
{
	if( IsFollowing() && !m_bVisiting )
		m_bJoined = true;
}

// The ground of a walking monster is not to be trusted on a train (the world is
// reported after a step), so it is the ground of the player and whether this one
// stands within it.
bool CTalkMonster::IsRidingWithPlayer( void )
{
	if( m_pCine || ( !AI_Setting( AI_EXT_TRAIL ) && !m_bSummoned ))
		return false;

	const Vector feet = GetAbsOrigin();
	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBaseEntity *player = UTIL_PlayerByIndex( i );
		if( !player || !FBitSet( player->pev->flags, FL_ONGROUND ))
			continue;
		CBaseEntity *ground = player->GetGroundEntity();
		if( ground && IsMovingGround( ground )
			&& feet.x > ground->pev->absmin.x && feet.x < ground->pev->absmax.x
			&& feet.y > ground->pev->absmin.y && feet.y < ground->pev->absmax.y
			&& feet.z > ground->pev->absmin.z - 8.0f && feet.z < ground->pev->absmax.z + 24.0f )
		{
			// the engine carries only what stands on it
			pev->groundentity = ground->edict();
			SetBits( pev->flags, FL_ONGROUND );
			return true;
		}
	}
	return false;
}

// a route is made of places in the world, which stay behind on a train or lift:
// whoever rides with a player stands where it is
void CTalkMonster::Move( float flInterval )
{
	if( IsRidingWithPlayer( ))
	{
		RouteClear();
		MovementComplete();
		m_IdealActivity = ACT_IDLE;
		return;
	}
	CSquadMonster::Move( flInterval );
}

void CTalkMonster::WalkToSpot( const Vector &spot )
{
	m_vecLastPosition = spot;
	ChangeSchedule( slFollowNearestNode );
}

bool CTalkMonster::IsWalkingToSpot( void ) const
{
	return m_pSchedule == slFollowNearestNode;
}

bool CTalkMonster::IsBadlyHurt( void ) const
{
	return pev->health < pev->max_health * AI_WOUNDED;
}

// the animation slows with the movement, so the feet do not slide
void CTalkMonster::AIWounds( void )
{
	const bool slow = IsBadlyHurt() && IsMoving()
		&& ( m_Activity == ACT_RUN || m_Activity == ACT_WALK )
		&& pev->sequence != LookupActivity( ACT_RUN_HURT ) && pev->sequence != LookupActivity( ACT_WALK_HURT );
	if( slow )
		pev->framerate = 0.7f;
	else if( m_bSlowed )
		pev->framerate = 1.0f;
	m_bSlowed = slow;
}

// what the story switches put before the own choice: cover for the badly hurt,
// then the goal of an order
Schedule_t *CTalkMonster::OrderSchedule( void )
{
	if( AI_Setting( AI_EXT_WOUNDS ) && IsBadlyHurt() && !m_bDown && !m_pCine && m_hEnemy != NULL
		&& m_MonsterState == MONSTERSTATE_COMBAT && HasConditions( bits_COND_SEE_ENEMY ) && gpGlobals->time > m_flNextWoundCover )
	{
		// not all the time, it has to fire back as well
		m_flNextWoundCover = gpGlobals->time + 8.0f;
		if( ai_hybrid_debug.value != 0.0f )
			ALERT( at_console, "ai %i: hurt, takes cover\n", entindex( ));
		return GetScheduleOfType( SCHED_TAKE_COVER_FROM_ENEMY );
	}

	if( !m_iOrder || m_bDown || m_pCine || ( !AI_Setting( AI_EXT_ORDERS ) && !m_bSummoned ) || m_iOrderTries >= 3
		|| ( m_MonsterState != MONSTERSTATE_IDLE && m_MonsterState != MONSTERSTATE_ALERT )
		|| HasConditions( bits_COND_NEW_ENEMY | bits_COND_LIGHT_DAMAGE | bits_COND_HEAVY_DAMAGE | bits_COND_HEAR_SOUND )
		|| ( m_vecOrder - GetAbsOrigin( )).Length2D() <= 48.0f )
		return NULL;
	m_iOrderTries++;
	m_vecLastPosition = m_vecOrder;
	return slFollowNearestNode;
}

void CTalkMonster::AIFollow( void )
{
	if( IsRidingWithPlayer() || IsBuilding( ))
		return;
	if( m_pSchedule == slFollowTrail )
		return;
	if( m_bTrailDucked && !m_bCoverDucked && !m_bOrderDucked )
		Duck( false );	// as soon as there is room
	if( FBitSet( pev->flags, FL_ONGROUND ))
		pev->iuser1 &= ~CF_BORROW_JUMP;	// a jump cut off by another schedule
	if( m_bVisiting )
		return;
	if( IsFollowing() && HopOffHead( ))
		return;

	if( gpGlobals->time < m_AI.nextDecision || !IsFollowing() || !m_hTargetEnt->IsPlayer() || m_pCine
		|| ( m_hEnemy != NULL && HasConditions( bits_COND_SEE_ENEMY ))
		|| ( m_MonsterState != MONSTERSTATE_IDLE && m_MonsterState != MONSTERSTATE_ALERT && m_MonsterState != MONSTERSTATE_COMBAT ))
		return;
	m_AI.nextDecision = gpGlobals->time + 1.0f;

	// left behind: it does not get nearer, or the leader is far away and out of sight
	const float distance = ( m_hTargetEnt->GetAbsOrigin() - GetAbsOrigin( )).Length();
	const bool stalled = distance > 200.0f && ( GetAbsOrigin() - m_vecTrailSeen ).Length2D() < 32.0f;
	m_vecTrailSeen = GetAbsOrigin();
	if( AI_Setting( AI_EXT_TRAIL ) && ( stalled || ( m_bTrailDucked && !m_bCoverDucked ) || ( distance > 320.0f && !FVisible( m_hTargetEnt ))))
	{
		if( StartTrail( static_cast<CBasePlayer *>( (CBaseEntity *)m_hTargetEnt )))
			return;
	}

	// only while it stands around next to its leader
	if( !AI_Setting( AI_EXT_ROOM ) || IsMoving() || m_hEnemy != NULL )
		return;

	Vector place;
	if( !AI_FollowPlace( this, m_hTargetEnt, place ))
		return;

	m_vecLastPosition = place;
	ChangeSchedule( slFollowNearestNode );
}

Schedule_t* CTalkMonster :: GetScheduleOfType ( int Type )
{
	switch( Type )
	{
	case SCHED_FAIL:
		// a follow schedule has failed
		if( IsFollowing() && m_pSchedule && FStrEq( m_pSchedule->pName, "Follow" ))
		{
			// with the trail it finds its leader again
			// the key of the map counts before the template
			int policy = m_iFollowFailPolicy > 0 ? m_iFollowFailPolicy : EntityTemplates_Behaviour( this ).followFail;
			// one who only a script may stop does not stop by itself
			if( policy == FOLLOW_FAIL_STOP && m_iFollowPolicy != 0 )
				policy = FOLLOW_FAIL_RETRY;

			if( policy == FOLLOW_FAIL_STOP && !AI_Setting( AI_EXT_TRAIL ))
				StopFollowing( FALSE );
			else if( policy == FOLLOW_FAIL_NEAREST && WorldGraph.m_fGraphPresent )
			{
				const int node = WorldGraph.FindNearestNode( m_hTargetEnt->GetAbsOrigin(), this );
				ALERT( at_aiconsole, "%s cannot keep up, node %i\n", GetClassname(), node );
				if( node >= 0 )
				{
					m_vecLastPosition = WorldGraph.m_pNodes[node].m_vecOrigin;
					return slFollowNearestNode;
				}
			}
		}
		break;

	case SCHED_MOVE_AWAY:
		return slMoveAway;

	case SCHED_MOVE_AWAY_FOLLOW:
		return slMoveAwayFollow;

	case SCHED_MOVE_AWAY_FAIL:
		return slMoveAwayFail;

	case SCHED_TLK_FOLLOW_TRAIL:
		return slFollowTrail;

	case SCHED_TARGET_FACE:
		// speak during 'use'
		if (RANDOM_LONG(0,99) < 2)
			//ALERT ( at_console, "target chase speak\n" );
			return slIdleSpeakWait;
		else
			return slIdleStand;
		
	case SCHED_IDLE_STAND:
		{	
			// if never seen player, try to greet him
			if (!FBitSet(m_bitsSaid, bit_saidHelloPlayer))
			{
				return slIdleHello;
			}

			// sustained light wounds?
			if (!FBitSet(m_bitsSaid, bit_saidWoundLight) && (pev->health <= (pev->max_health * 0.75)))
			{
				//SENTENCEG_PlayRndSz( ENT(pev), m_szGrp[TLK_WOUND], 1.0, ATTN_IDLE, 0, GetVoicePitch() );
				//CTalkMonster::g_talkWaitTime = gpGlobals->time + RANDOM_FLOAT(2.8, 3.2);
				PlaySentence( m_szGrp[TLK_WOUND], RANDOM_FLOAT(2.8, 3.2), VOL_NORM, ATTN_IDLE );
				SetBits(m_bitsSaid, bit_saidWoundLight);
				return slIdleStand;
			}
			// sustained heavy wounds?
			else if (!FBitSet(m_bitsSaid, bit_saidWoundHeavy) && (pev->health <= (pev->max_health * 0.5)))
			{
				//SENTENCEG_PlayRndSz( ENT(pev), m_szGrp[TLK_MORTAL], 1.0, ATTN_IDLE, 0, GetVoicePitch() );
				//CTalkMonster::g_talkWaitTime = gpGlobals->time + RANDOM_FLOAT(2.8, 3.2);
				PlaySentence( m_szGrp[TLK_MORTAL], RANDOM_FLOAT(2.8, 3.2), VOL_NORM, ATTN_IDLE );
				SetBits(m_bitsSaid, bit_saidWoundHeavy);
				return slIdleStand;
			}

			// talk about world
			if (FOkToSpeak() && RANDOM_LONG(0,m_nSpeak * 2) == 0)
			{
				//ALERT ( at_console, "standing idle speak\n" );
				return slIdleSpeak;
			}
			
			if ( !IsTalking() && HasConditions ( bits_COND_SEE_CLIENT ) && RANDOM_LONG( 0, 6 ) == 0 )
			{
				CBaseEntity *pPlayer = NearestPlayer( GetAbsOrigin( ));

				if ( pPlayer )
				{
					// watch the client.
					UTIL_MakeVectors ( pPlayer->GetAbsAngles() );
					if ( ( pPlayer->GetAbsOrigin() - GetAbsOrigin() ).Length2D() < TLK_STARE_DIST	&& 
						 UTIL_DotPoints( pPlayer->GetAbsOrigin(), GetAbsOrigin(), gpGlobals->v_forward ) >= m_flFieldOfView )
					{
						// go into the special STARE schedule if the player is close, and looking at me too.
						return &slTlkIdleWatchClient[ 1 ];
					}

					return slTlkIdleWatchClient;
				}
			}
			else
			{
				if (IsTalking())
					// look at who we're talking to
					return slTlkIdleEyecontact;
				else
					// regular standing idle
					return slIdleStand;
			}


			// NOTE - caller must first CTalkMonster::GetScheduleOfType, 
			// then check result and decide what to return ie: if sci gets back
			// slIdleStand, return slIdleSciStand
		}
		break;
	}

	return CBaseMonster::GetScheduleOfType( Type );
}

//=========================================================
// IsTalking - am I saying a sentence right now?
//=========================================================
BOOL CTalkMonster :: IsTalking( void )
{
	if ( m_flStopTalkTime > gpGlobals->time )
	{
		return TRUE;
	}

	return FALSE;
}

//=========================================================
// If there's a player around, watch him.
//=========================================================
// the map can say that followers stay with their player: "coop_follow_handover" 0
static bool HandsOver( void )
{
	const CWorld *world = static_cast<CWorld *>( g_pWorld );
	return g_pGameRules->IsCoOp() && world && !world->m_bNoFollowHandover;
}

// alive, still connected and playing
static bool CanLead( CBaseEntity *player )
{
	return player && player->IsAlive() && player->pev->takedamage != DAMAGE_NO && !FBitSet( player->pev->flags, FL_SPECTATOR );
}

void CTalkMonster :: CheckLeader( void )
{
	if( !HandsOver() || m_pCine || !IsAlive( ))
		return;

	const bool following = m_hTargetEnt != NULL && m_hTargetEnt->IsPlayer();
	if( following ? CanLead( m_hTargetEnt ) : !m_bNoLeader )
		return;

	CBaseEntity *nearest = NULL;
	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBaseEntity *player = UTIL_PlayerByIndex( i );
		if( CanLead( player ) && ( !nearest || ( player->GetAbsOrigin() - GetAbsOrigin( )).Length()
			< ( nearest->GetAbsOrigin() - GetAbsOrigin( )).Length( )))
			nearest = player;
	}

	// whatever it was doing goes on, only for someone else
	m_hTargetEnt = nearest;
	m_bNoLeader = !nearest;
	if( m_movementGoal == MOVEGOAL_TARGETENT )
		RouteClear();
	if( nearest )
		ALERT( at_aiconsole, "coop: %s \"%s\" now follows %s\n", GetClassname(), GetTargetname(), STRING( nearest->pev->netname ));
}

void CTalkMonster :: PrescheduleThink ( void )
{
	CheckLeader();

	if ( !HasConditions ( bits_COND_SEE_CLIENT ) )
	{
		SetConditions ( bits_COND_CLIENT_UNSEEN );
	}
	CallMedic();
}

void CTalkMonster :: PlayCallForMedic( void )
{
	if ( !FBitSet( m_bitsSaid, bit_saidWoundHeavy ))
	{
		PlaySentence( m_szGrp[TLK_MORTAL], 2, VOL_NORM, ATTN_NORM );
		SetBits( m_bitsSaid, bit_saidWoundHeavy );
	}
}

//=========================================================
// CallMedic - the nearest medic that sees me comes to help
//=========================================================
void CTalkMonster :: CallMedic( void )
{
	constexpr float CALL_DISTANCE = 1024.0f, CALL_DELAY = 5.0f;

	if ( pev->health > pev->max_health * 0.5f || gpGlobals->time < m_flNextMedicCall )
		return;
	if ( pev->deadflag != DEAD_NO || m_IdealMonsterState == MONSTERSTATE_SCRIPT || m_IdealMonsterState == MONSTERSTATE_PRONE
		|| ( m_MonsterState != MONSTERSTATE_IDLE && m_MonsterState != MONSTERSTATE_ALERT ))
		return;
	m_flNextMedicCall = gpGlobals->time + CALL_DELAY;

	CTalkMonster *pMedic = NULL;
	float flNearest = CALL_DISTANCE;
	for ( CBaseEntity *pEntity = NULL; ( pEntity = UTIL_FindEntityByClassname( pEntity, "monster_human_medic_ally" )) != NULL; )
	{
		CTalkMonster *pOther = pEntity->MyTalkMonsterPointer();
		const float flDistance = ( pEntity->GetAbsOrigin() - GetAbsOrigin( )).Length();
		if ( pOther && pOther != this && flDistance < flNearest && pOther->ReadyToHeal() && pOther->IRelationship( this ) <= R_NO && pOther->FVisible( this ))
		{
			pMedic = pOther;
			flNearest = flDistance;
		}
	}
	if ( !pMedic )
		return;
	if ( !IsTalking( ))
		PlayCallForMedic();
	pMedic->StartHealing( this );
}

// try to smell something
void CTalkMonster :: TrySmellTalk( void )
{
	if ( !FOkToSpeak() )
		return;

	// clear smell bits periodically
	if ( gpGlobals->time > m_flLastSaidSmelled  )
	{
//		ALERT ( at_aiconsole, "Clear smell bits\n" );
		ClearBits(m_bitsSaid, bit_saidSmelled);
	}
	// smelled something?
	if (!FBitSet(m_bitsSaid, bit_saidSmelled) && HasConditions ( bits_COND_SMELL ))
	{
		PlaySentence( m_szGrp[TLK_SMELL], RANDOM_FLOAT(2.8, 3.2), VOL_NORM, ATTN_IDLE );
		m_flLastSaidSmelled = gpGlobals->time + 60;// don't talk about the stinky for a while.
		SetBits(m_bitsSaid, bit_saidSmelled);
	}
}



int CTalkMonster::IRelationship( CBaseEntity *pTarget )
{
	if ( pTarget->IsPlayer() )
		if ( m_afMemory & bits_MEMORY_PROVOKED )
			return R_HT;
	return CBaseMonster::IRelationship( pTarget );
}


void CTalkMonster::StopFollowing( BOOL clearSchedule, bool speak )
{
	m_bNoLeader = false;

	if ( IsFollowing() )
	{
		if ( speak && !(m_afMemory & bits_MEMORY_PROVOKED) )
		{
			PlaySentence( m_szGrp[TLK_UNUSE], RANDOM_FLOAT(2.8, 3.2), VOL_NORM, ATTN_IDLE );
			m_hTalkTarget = m_hTargetEnt;
		}

		if ( m_movementGoal == MOVEGOAL_TARGETENT )
			RouteClear(); // Stop him from walking toward the player
		m_hTargetEnt = NULL;
		if ( clearSchedule )
			ClearSchedule();
		if ( m_hEnemy != NULL )
			m_IdealMonsterState = MONSTERSTATE_COMBAT;
	}
}


void CTalkMonster::StartFollowing( CBaseEntity *pLeader, bool speak )
{
	if ( m_pCine )
		m_pCine->CancelScript();

	if ( m_hEnemy != NULL )
		m_IdealMonsterState = MONSTERSTATE_ALERT;

	m_hTargetEnt = pLeader;
	m_bNoLeader = false;
	m_iOrder = 0;	// follows again, by use as well
	if ( speak )
		PlaySentence( m_szGrp[TLK_USE], RANDOM_FLOAT(2.8, 3.2), VOL_NORM, ATTN_IDLE );
	m_hTalkTarget = m_hTargetEnt;
	ClearConditions( bits_COND_CLIENT_PUSH );
	ClearSchedule();
}


BOOL CTalkMonster::CanFollow( void )
{
	if ( m_MonsterState == MONSTERSTATE_SCRIPT || m_IdealMonsterState == MONSTERSTATE_SCRIPT )
	{
		if ( !m_pCine || !m_pCine->CanInterrupt() )
			return FALSE;
	}
	
	if ( !IsAlive() )
		return FALSE;

	return !IsFollowing();
}


bool CTalkMonster :: IsUsefulFor( CBasePlayer *pPlayer )
{
	// "player_can_interact" of the template
	return EntityTemplates_Behaviour( this ).playerCanInteract != 0 && ( CanFollow() || IsFollowing( ));
}

void CTalkMonster :: FollowerUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	// Don't allow use during a scripted_sentence
	if ( m_useTime > gpGlobals->time )
		return;

	if( pCaller != NULL && pCaller->IsPlayer() && EntityTemplates_Behaviour( this ).playerCanInteract == 0 )
		return;

	if ( pCaller != NULL && pCaller->IsPlayer() && m_iFollowPolicy != FOLLOW_SCRIPTED )
	{
		// Pre-disaster followers can't be used
		if ( IsLockedByMaster( pActivator ) || pev->spawnflags & SF_MONSTER_PREDISASTER || m_iFollowPolicy == FOLLOW_SCRIPTED_DECLINE )
		{
			DeclineFollowing();
		}
		// in a cooperative game another player can take it over
		else if ( CanFollow() || ( HandsOver() && IsFollowing() && m_hTargetEnt != pCaller && IsAlive( )))
		{
			LimitFollowers( pCaller, TeamFollowers( ));

			if ( m_afMemory & bits_MEMORY_PROVOKED )
				ALERT( at_console, "I'm not following you, you evil person!\n" );
			else
			{
				if( IsFollowing( ))
					ALERT( at_aiconsole, "coop: %s \"%s\" is taken over by %s\n", GetClassname(), GetTargetname(), STRING( pCaller->pev->netname ));
				StartFollowing( pCaller );
				SetBits(m_bitsSaid, bit_saidHelloPlayer);	// Don't say hi after you've started following
			}
		}
		else
		{
			StopFollowing( TRUE );
		}
	}
}

// The map wants the monster to follow or to stay, without a sentence.
CTalkMonster::FOLLOW_RESULT CTalkMonster :: ScriptedFollow( CBaseEntity *pPlayer, USE_TYPE useType )
{
	if ( !IsAlive() || !pPlayer )
		return FOLLOW_REFUSED;
	if (( m_MonsterState == MONSTERSTATE_SCRIPT || m_IdealMonsterState == MONSTERSTATE_SCRIPT ) && ( !m_pCine || !m_pCine->CanInterruptByOthers( )))
		return FOLLOW_BUSY;
	if ( IsLockedByMaster( pPlayer ) || FBitSet( pev->spawnflags, SF_MONSTER_PREDISASTER ))
		return FOLLOW_REFUSED;

	const bool following = IsFollowing() != FALSE;
	const bool start = useType == USE_ON || ( useType != USE_OFF && !following );
	if ( start == following )
		return FOLLOW_NO_CHANGE;
	if ( !start )
	{
		StopFollowing( TRUE, false );
		return FOLLOW_STOPPED;
	}
	if ( HasMemory( bits_MEMORY_PROVOKED ))
		return FOLLOW_REFUSED;

	LimitFollowers( pPlayer, TeamFollowers( ));
	StartFollowing( pPlayer, false );
	SetBits( m_bitsSaid, bit_saidHelloPlayer );
	return FOLLOW_STARTED;
}

void CTalkMonster::KeyValue( KeyValueData *pkvd )
{
	if (FStrEq(pkvd->szKeyName, "teamname"))
	{
		m_iszTeamName = ALLOC_STRING( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "teammate"))
	{
		m_iTeammate = atoi( KeyNumber( pkvd )) ? 2 : 1;
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "followage_policy"))
	{
		m_iFollowPolicy = atoi( KeyNumber( pkvd ));
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "followfailpolicy"))
	{
		m_iFollowFailPolicy = Q_atoi( KeyNumber( pkvd ));
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "UseSentence"))
	{
		m_iszUse = ALLOC_STRING(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "UnUseSentence"))
	{
		m_iszUnUse = ALLOC_STRING(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "RefusalSentence")) //LRC
	{
		m_iszDecline = ALLOC_STRING(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else if (ReadKey( pkvd, "alert_friends", m_iAlertFriends ) || ReadKey( pkvd, "alertable_by_friends", m_iAlertable )
		|| ReadKey( pkvd, "voicepitch", m_iCustomPitch ) || ReadKey( pkvd, "suspicious", m_bPreProvoked ))
	{
	}
	else if (FStrEq(pkvd->szKeyName, "tolerance"))
	{
		m_iTolerance = Q_atoi( KeyNumber( pkvd ));
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "SpeakAs")) //LRC
	{
		m_iszSpeakAs = ALLOC_STRING(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else 
		CBaseMonster::KeyValue( pkvd );
}


void CTalkMonster::Precache( void )
{
	ApplyCustomSentences();
}

void CTalkMonster::ApplyCustomSentences( void )
{
	if ( m_iszUse )
		m_szGrp[TLK_USE] = STRING( m_iszUse );
	if ( m_iszUnUse )
		m_szGrp[TLK_UNUSE] = STRING( m_iszUnUse );
	if ( m_iszDecline ) //LRC
		m_szGrp[TLK_DECLINE] = STRING( m_iszDecline );
}



void CTalkMonster :: MoveOutOfTheWay( CBaseMonster *pOther )
{
	if( !IsAlive() || IsTalking() || m_MonsterState == MONSTERSTATE_SCRIPT || m_MonsterState == MONSTERSTATE_COMBAT )
		return;
	if( FBitSet( pev->spawnflags, SF_MONSTER_IGNORE_PUSH ) || IRelationship( pOther ) != R_AL )
		return;

	SetConditions( bits_COND_CLIENT_PUSH );
	MakeIdealYaw( pOther->GetAbsOrigin() );
}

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
#ifndef TALKMONSTER_H
#define TALKMONSTER_H

#define FOLLOW_FAIL_DEFAULT	0	// keeps trying
#define FOLLOW_FAIL_REGULAR	1
#define FOLLOW_FAIL_RETRY	1	// keeps trying
#define FOLLOW_FAIL_STOP	2	// stops following
#define FOLLOW_FAIL_NEAREST	3	// runs to the path node nearest to its leader

#ifndef MONSTERS_H
#include "monsters.h"
#endif
#include "squadmonster.h"

//=========================================================
// Talking monster base class
// Used for scientists and barneys
//=========================================================

#define TALKRANGE_MIN 500.0				// don't talk to anyone farther away than this

#define TLK_STARE_DIST	128				// anyone closer than this and looking at me is probably staring at me.

#define bit_saidDamageLight		(1<<0)	// bits so we don't repeat key sentences
#define bit_saidDamageMedium		(1<<1)
#define bit_saidDamageHeavy		(1<<2)
#define bit_saidHelloPlayer		(1<<3)
#define bit_saidWoundLight		(1<<4)
#define bit_saidWoundHeavy		(1<<5)
#define bit_saidHeard		(1<<6)
#define bit_saidSmelled		(1<<7)

#define TLK_CFRIENDS		4

typedef enum
{
	TLK_ANSWER = 0,
	TLK_QUESTION,
	TLK_IDLE,
	TLK_STARE,
	TLK_USE,
	TLK_UNUSE,
	TLK_DECLINE, //LRC- refuse to accompany
	TLK_STOP,
	TLK_NOSHOOT,
	TLK_HELLO,
	TLK_PHELLO,
	TLK_PIDLE,
	TLK_PQUESTION,
	TLK_PLHURT1,
	TLK_PLHURT2,
	TLK_PLHURT3,
	TLK_SMELL,
	TLK_WOUND,
	TLK_MORTAL,

	TLK_CGROUPS,					// MUST be last entry
} TALKGROUPNAMES;


enum
{
	SCHED_CANT_FOLLOW = LAST_COMMON_SCHEDULE + 1,
	SCHED_MOVE_AWAY,		// Try to get out of the player's way
	SCHED_MOVE_AWAY_FOLLOW,	// same, but follow afterward
	SCHED_MOVE_AWAY_FAIL,	// Turn back toward player
	SCHED_TLK_FOLLOW_TRAIL,	// ai_hybrid: walks the way of the lost leader

	LAST_TALKMONSTER_SCHEDULE,		// MUST be last
};

enum
{
	TASK_CANT_FOLLOW = LAST_COMMON_TASK + 1,
	TASK_MOVE_AWAY_PATH,
	TASK_WALK_PATH_FOR_UNITS,

	TASK_TLK_RESPOND,		// say my response
	TASK_TLK_SPEAK,			// question or remark
	TASK_TLK_HELLO,			// Try to say hello to player
	TASK_TLK_HEADRESET,		// reset head position
	TASK_TLK_STOPSHOOTING,	// tell player to stop shooting friend
	TASK_TLK_STARE,			// let the player know I know he's staring at me.
	TASK_TLK_LOOK_AT_CLIENT,// faces player if not moving and not talking and in idle.
	TASK_TLK_CLIENT_STARE,	// same as look at client, but says something if the player stares.
	TASK_TLK_EYECONTACT,	// maintain eyecontact with person who I'm talking to
	TASK_TLK_IDEALYAW,		// set ideal yaw to face who I'm talking to
	TASK_FACE_PLAYER,		// Face the player
	TASK_TLK_FOLLOW_TRAIL,

	LAST_TALKMONSTER_TASK,			// MUST be last
};

#include "ai_hybrid.h"

class CTalkMonster : public CSquadMonster
{
	DECLARE_CLASS( CTalkMonster, CSquadMonster );
public:
	bool IsDisplaceable( void ) const override { return true; }
	// the key "tolerance": how much friendly fire it takes
	bool			PlayerHitProvokes( entvars_t *pevAttacker );
	short			m_iTolerance;		// 0 is the usual behaviour
	int			m_iAlertFriends;	// killed by the player: 0/1 always, 2 if not in combat, 3 never
	int			m_iAlertable;		// by the death of a friend: 0 by the tolerance, 1 yes, 2 no
	int			m_iCustomPitch;		// key "voicepitch", 0 is the usual one
	BOOL			m_bPreProvoked;		// key "suspicious"
	void			StartMonster( void );
	short			m_cPlayerHits;
	float			m_flLastPlayerHit;
	void			TalkInit( void );				
	CBaseEntity		*FindNearestFriend(BOOL fPlayer);
	float			TargetDistance( void );
	void			StopTalking( void ) { SentenceStop(); }
	
	// Base Monster functions
	void			Precache( void );
	int			TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType);
	void			Touch(	CBaseEntity *pOther );
	void			Killed( entvars_t *pevAttacker, int iGib );
	int			IRelationship ( CBaseEntity *pTarget );
	virtual int		CanPlaySentence( BOOL fDisregardState );
	virtual void		PlaySentence( const char *pszSentence, float duration, float volume, float attenuation );
	void			PlayScriptedSentence( const char *pszSentence, float duration, float volume, float attenuation, BOOL bConcurrent, CBaseEntity *pListener );
	void			KeyValue( KeyValueData *pkvd );

	// AI functions
	void			SetActivity ( Activity newActivity );
	Schedule_t		*GetScheduleOfType ( int Type );
	void			StartTask( Task_t *pTask );
	void			RunTask( Task_t *pTask );
	void			HandleAnimEvent( MonsterEvent_t *pEvent );
	void			PrescheduleThink( void );
	
	DECLARE_DATADESC();

	// Conversations / communication
	int			GetVoicePitch( void );
	sound_modifier_t	GetVoice( void ) { return { 1.0f, GetVoicePitch() / 100.0f }; }
	void			IdleRespond( void );
	int			FIdleSpeak( void );
	int			FIdleStare( void );
	int			FIdleHello( void );
	void			IdleHeadTurn( const Vector &vecFriend );
	int			FOkToSpeak( void );
	void			TrySmellTalk( void );
	CBaseEntity		*EnumFriends( CBaseEntity *pentPrevious, int listNumber, BOOL bTrace );
	void			AlertFriends( void );
	void			ShutUpFriends( void );
	BOOL			IsTalking( void );
	void			Talk( float flDuration );	
	// For following
	CTalkMonster		*MyTalkMonsterPointer( void ) { return this; }
	// guards and scientists don't form squads
	CSquadMonster		*MySquadMonsterPointer( void ) override { return FBitSet( m_afCapability, bits_CAP_SQUAD ) ? this : NULL; }
	BOOL			CanFollow( void );
	bool			IsUsefulFor( CBasePlayer *pPlayer ) override;
	// a script can also have the player as its target
	void			AllowUse( void ) { m_useTime = 0.0f; }	// also while it talks
	BOOL			IsFollowing( void ) { return !m_pCine && m_hTargetEnt != NULL && m_hTargetEnt->IsPlayer(); }
	void			StopFollowing( BOOL clearSchedule ) { StopFollowing( clearSchedule, true ); }
	void			StopFollowing( BOOL clearSchedule, bool speak );
	void			StartFollowing( CBaseEntity *pLeader, bool speak = true );
	void			CheckLeader( void );	// cooperative games: goes on with another player
	bool			m_bNoLeader;		// the leader is gone and nobody else is there yet
	void AIFollow( void ) override;	// ai_hybrid: keeps out of the way of its leader
	// walking the trail of the leader, see talk_trail.cpp
	bool			StartTrail( CBasePlayer *leader );
	void			RunTrail( void );
	bool			Duck( bool duck );	// false: no room to stand up
	void			DuckPose( bool moving );	// own animation or the legs of the player
	bool			AICanDuck( void ) const override { return true; }
	void			AIPosture( void ) override;
	bool			IsRidingWithPlayer( void );
	void			Move( float flInterval = 0.1 ) override;
	void			WalkToSpot( const Vector &spot );
	void			AIDuty( void ) override;
	virtual bool		TeamSoldier( void ) const { return false; }	// joins the team by following
	bool			IsTeammate( void ) const { return m_iTeammate == 2 || ( m_iTeammate == 0 && m_bJoined && TeamSoldier( )); }
	int			m_iTeammate;		// key "teammate": 0 usual, 1 never, 2 always
	string_t		m_iszTeamName;
	// ai_team_orders, talk_orders.cpp
	void			AIOrder( void ) override;
	Schedule_t		*OrderSchedule( void ) override;
	// the engineer of Opposing Force can, see item_scrap_pile
	virtual bool		CanBuildTurret( void ) { return false; }
	virtual bool		BuildTurret( const Vector &spot ) { return false; }
	virtual bool		IsBuilding( void ) const { return false; }
	virtual bool		HasTurrets( void ) const { return false; }
	virtual bool		AutoTurret( void ) const { return false; }
	virtual void		SetAutoTurret( bool on ) {}
	virtual bool		DismantleTurret( void ) { return false; }
	bool			IsWalkingToSpot( void ) const;
	bool			m_bOrderDucked;
	void			AIWounds( void ) override;
	bool			IsBadlyHurt( void ) const;
	float			m_flNextWoundCover;
	bool			m_bSlowed;		// not saved
	void			GiveOrder( int order, const Vector &spot, CBaseEntity *player );
	// trigger_team_gather: walks or is put to the place, whatever the story switches say
	void			Summon( const Vector &spot, CBaseEntity *player, bool atOnce );
	bool			Summoned( void ) const override { return m_bSummoned; }
	bool			m_bSummoned;		// has been called by the map once
	int			m_iOrder;		// team_order_t
	Vector			m_vecOrder;
	int			m_iOrderTries;	// not saved		// key "teamname": shown in the HUD instead of the role
	bool			m_bJoined;		// has followed the player
	bool			m_bVisiting;		// its target is a player it only treats, not its leader

	// ai_team_revive, talk_down.cpp
	bool			IsDown( void ) const { return m_bDown; }
	float			DownTimeLeft( void ) const { return m_flDownUntil - gpGlobals->time; }
	bool			GoDown( float damage, int damageType );
	void			Revive( void );
	void			HitWhileDown( float damage, int damageType );
	void			DieDown( int gib );
	void			StandUp( void );
	void EXPORT		DownThink( void );
	virtual int		RevivesLeft( void ) const { return 0; }
	bool			m_bDown;
	bool			m_bRising;
	float			m_flDownUntil;
	bool			m_bCoverDucked;
	float			m_flStandView;		// eye height while ducked
	void			TrailJump( const Vector &goal );
	bool			ComradeAt( const Vector &spot );
	bool			HopOffHead( void );
	int			m_iTrailNext;
	bool			m_bTrailDucked;
	float			m_flTrailJump;		// start of the jump, 0 on the ground
	Vector			m_vecTrailSpeed;	// forward speed of the jump
	Vector			m_vecTrailGoal;		// where it lands
	Vector			m_vecTrailSeen;		// where it was a second ago
	float			m_flTrailBlocked;
	void			ApplyCustomSentences( void );

	enum FOLLOW_RESULT { FOLLOW_REFUSED = 0, FOLLOW_BUSY, FOLLOW_NO_CHANGE, FOLLOW_STARTED, FOLLOW_STOPPED };
	FOLLOW_RESULT	ScriptedFollow( CBaseEntity *pPlayer, USE_TYPE useType );
	virtual void		DeclineFollowing( void ) {}
	void			LimitFollowers( CBaseEntity *pPlayer, int maxFollowers );

	void 			FollowerUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	
	virtual void		SetAnswerQuestion( CTalkMonster *pSpeaker );
	virtual int		FriendNumber( int arrayNumber )	{ return arrayNumber; }
	virtual const char	*FriendName( int arrayNumber )	{ return m_szFriends[FriendNumber( arrayNumber )]; }	// or NULL
	virtual int		MaxFollowers( void )	{ return 1; }	// others that may follow the same player
	int			TeamFollowers( void )	// the same with ai_team_size
	{
		const int size = AI_Setting( AI_EXT_TEAM );
		return size > 0 ? size - 1 : MaxFollowers();
	}

	// medics
	virtual bool		ReadyToHeal( void )	{ return false; }
	virtual void		StartHealing( CBaseEntity *pPatient ) {}
	virtual void		PlayCallForMedic( void );
	void			CallMedic( void );	// if badly wounded
	
	static char	*m_szFriends[TLK_CFRIENDS];	// array of friend names
	static float	g_talkWaitTime;
	
	int		m_bitsSaid;		// set bits for sentences we don't want repeated
	int		m_nSpeak;			// number of times initiated talking
	int		m_voicePitch;		// pitch of voice for this head
	const char	*m_szGrp[TLK_CGROUPS];	// sentence group names
	float		m_useTime;		// Don't allow +USE until this time
	enum { FOLLOW_DEFAULT = 0, FOLLOW_SCRIPTED, FOLLOW_SCRIPTED_DECLINE };
	int	m_iFollowPolicy;	// FOLLOW_SCRIPTED: only the map can make it follow
	int	m_iFollowFailPolicy;	// FOLLOW_FAIL_*, what it does when it cannot keep up
	void	MoveOutOfTheWay( CBaseMonster *pOther ) override;
	int		m_iszUse;			// Custom +USE sentence group (follow)
	int		m_iszUnUse;		// Custom +USE sentence group (stop following)
	int		m_iszDecline;		// Custom +USE sentence group (refuse to follow) LRC
	int		m_iszSpeakAs;		// Change the prefix for all this monster's speeches LRC

	float		m_flLastSaidSmelled;	// last time we talked about something that stinks
	float		m_flNextMedicCall;	// don't save, go to zero
	float		m_flStopTalkTime;		// when in the future that I'll be done saying this sentence.

	EHANDLE		m_hTalkTarget;		// who to look at while talking
	char		m_szSaid[32];		// group and number of the last sentence of a group
	char		m_szAsked[32];		// the question this one was asked, for a reply of its own
	CUSTOM_SCHEDULES;
};


// Clients can push talkmonsters out of their way
#define		bits_COND_CLIENT_PUSH		( bits_COND_SPECIAL1 )
// Don't see a client right now.
#define		bits_COND_CLIENT_UNSEEN		( bits_COND_SPECIAL2 )


#endif		//TALKMONSTER_H


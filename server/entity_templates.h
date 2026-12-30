/*
 * Templates of entities: the file templates/entities.json changes model, sounds, looks, health and so on
 * for all entities of a class or for those with the key "ent_template". Format as in halflife-featureful.
 * Copyright (C) 2026 PrimeXT contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once
#include <optional>

class CBaseEntity;
class CBaseMonster;
#include <string>
#include <string_view>
#include <vector>
#include "config_file.h"

class CBaseEntity;

void EntityTemplates_Init( void );		// registers the command "dump_templates"
void EntityTemplates_Load( void );		// for every map, after the sound scripts and visuals
void EntityTemplates_Unload( void );	// when the map ends, before its strings are freed
// Adds the templates that are written in another file. Those that exist already stay as they are.
void EntityTemplates_Read( std::string_view text, const char *fileName );
const config::ErrorList &EntityTemplates_Errors( void );

// What the template of the entity puts in place of a name, NULL if it doesn't change it.
// Projectiles without an own template use that of the entity that has launched them.
const std::string *EntityTemplates_SoundScript( const CBaseEntity *entity, const char *name );
const std::string *EntityTemplates_Visual( const CBaseEntity *entity, const char *name );
const char *EntityTemplates_Sound( const CBaseEntity *entity, const char *sample );	// returns the sample if nothing changes
const char *EntityTemplates_GibModel( const CBaseEntity *entity );	// NULL: the usual one
void EntityTemplates_ApplyToGib( const CBaseEntity *victim, CBaseEntity *gib );

// "npc_behavior": { "chase_enemy_failed": ... }, what a monster does that cannot reach its enemy
enum { CHASE_FAILED_FAIL, CHASE_FAILED_RETREAT, CHASE_FAILED_WANDER, CHASE_FAILED_RETREAT_OR_WANDER };
int EntityTemplates_ChaseFailed( const CBaseEntity *entity );	// -1: as the class does

// the other switches of "npc_behavior", -1 and 0: as the class does
struct template_behaviour_t
{
	int	followFail = 0;	// "on_follow_fail", a FOLLOW_FAIL_* of talkmonster.h
	int	playerCanInteract = -1;
	int	investigateSounds = -1;
	int	coverFromDanger = -1;
	int	fallOffLedges = -1;
};
const template_behaviour_t &EntityTemplates_Behaviour( const CBaseEntity *entity );

void EntityTemplates_Precache( CBaseEntity *entity );

// false: the template of the monster has its own sound for this animation event of an attack
bool EntityTemplates_KeepsAttackSound( CBaseMonster *monster, int event, const char *name );
// after the event: "hit_soundscript" and the like, blood. hit: 1 something was hit, -1 missed, 0 no attack
void EntityTemplates_AttackDone( CBaseMonster *monster, int event, int hit, CBaseEntity *hurt, float oldHealth );

// "leap_attack"
struct template_leap_t
{
	std::optional<bool>	blood, hitOnGround, touchEarly;
	int	jumpVolume = 0, hitVolume = 0;
};
const template_leap_t &EntityTemplates_Leap( const CBaseEntity *monster );
void EntityTemplates_LeapVolume( CBaseEntity *monster, int volume );
void EntityTemplates_Blood( CBaseEntity *attacker, CBaseEntity *hurt, float oldHealth );	// before Precache of the entity
void EntityTemplates_Inherit( CBaseEntity *child, const CBaseEntity *owner );

// The entity whose Precache or Spawn is running. Names that it precaches belong to its template.
CBaseEntity *EntityTemplates_Current( void );
// Projectiles that are created or precached meanwhile use this template.
class CProjectileTemplateScope
{
public:
	explicit CProjectileTemplateScope( const std::string &name );	// "" for none
	~CProjectileTemplateScope();
	CProjectileTemplateScope( const CProjectileTemplateScope & ) = delete;
	CProjectileTemplateScope &operator=( const CProjectileTemplateScope & ) = delete;
};

class CTemplateScope
{
public:
	explicit CTemplateScope( CBaseEntity *entity );
	~CTemplateScope();
	CTemplateScope( const CTemplateScope & ) = delete;
	CTemplateScope &operator=( const CTemplateScope & ) = delete;

private:
	CBaseEntity *m_previous;
};

// Around Spawn: values that the map doesn't set come from the template.
class CTemplateSpawn
{
public:
	explicit CTemplateSpawn( CBaseEntity *entity );
	void Finish( CBaseEntity *entity );	// after Spawn

private:
	int	m_keep = 0;	// VISUAL_* that the map has set
};

// "skill": the value of the current level for this entity, else that of the game
float EntityTemplates_Skill( const CBaseEntity *entity, const char *name );
// "trace_hull_attacks": changes the attack of the current animation event, and what it does to the one that was hit
void EntityTemplates_MeleeTrace( class CBaseMonster *monster, float &distance, float &height, int &damage, int &types );
void EntityTemplates_MeleeAftermath( class CBaseMonster *monster, int event, CBaseEntity *hurt, const Vector &oldPunch, const Vector &oldVelocity );
// "check_melee_attack1" and "2" (attack 0 and 1): -1 without, else whether the monster attacks now
int EntityTemplates_CheckMelee( const CBaseEntity *monster, int attack, float dot, float distance );
// "leap_attack" of the monsters that jump at their enemy
float EntityTemplates_LeapSpeed( const CBaseEntity *monster, float usual );
float EntityTemplates_LeapHeight( const CBaseEntity *monster, float usual );
// "projectile", before the damage rules of the victim
void EntityTemplates_ProjectileDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float &damage );
void EntityTemplates_ProjectileRadius( entvars_t *pevInflictor, entvars_t *pevAttacker, float &damage, float &radius );
// "pressure_wave" of a monster: factor on the size of its wave
float EntityTemplates_PressureWave( const CBaseEntity *entity, float usual );
// "projectile": the flare of a rocket, "effect_flags" take its place
int EntityTemplates_ProjectileEffects( const CBaseEntity *projectile, int usual );
// "detonate_on_touch" of grenades and spores, "usual" without it
bool EntityTemplates_DetonateOnTouch( const CBaseEntity *projectile, const CBaseEntity *other, bool usual );
// "aura_radius_damage_info" of the displacer ball
void EntityTemplates_ProjectileAura( const CBaseEntity *projectile, float &damage, float &radius );
void EntityTemplates_Frame( void );	// tracers and effects of what has just been launched
// "jumping": NULL without settings; monsters only jump with "ability"
const struct monster_jump_t *EntityTemplates_Jumping( const CBaseEntity *monster );
bool EntityTemplates_CanJump( const CBaseEntity *monster );
// "supply" of an item
float EntityTemplates_SupplyHealth( const CBaseEntity *item, float usual );
float EntityTemplates_SupplyArmor( const CBaseEntity *item, float usual );
float EntityTemplates_SupplyAirTime( const CBaseEntity *item, float usual );	// "air_time" of item_airtank
bool EntityTemplates_SupplyOverheal( const CBaseEntity *item );	// "allow_overheal": past the full health
bool EntityTemplates_SupplyOvercharge( const CBaseEntity *item );	// "allow_armor_overcharge"
bool EntityTemplates_SupplyArmorNeedsSuit( const CBaseEntity *item );	// "armor_requires_suit"
bool EntityTemplates_SupplyChargesMedkit( const CBaseEntity *item );	// "allow_medkit_charge"
bool EntityTemplates_SupplyReportsArmor( const CBaseEntity *item );	// "suit_armor_update"
int EntityTemplates_SupplyAmmo( const CBaseEntity *item, const char *name, int usual );
std::vector<std::pair<std::string, int>> EntityTemplates_SupplyAmmoList( const CBaseEntity *item );
float EntityTemplates_LeapDamage( const CBaseEntity *monster, float usual );
void EntityTemplates_LeapPunch( const CBaseEntity *monster, CBaseEntity *hurt );	// after the usual punch
// "gib_disposition": the pieces of the body, NULL without; the model of one of them, NULL: the usual one
struct template_gib_t;
const std::vector<struct template_gib_t> *EntityTemplates_GibDisposition( const CBaseEntity *entity );
const char *EntityTemplates_GibPieceModel( const template_gib_t &gib );
// "soundmask": what the monster hears, "usual" without the property
int EntityTemplates_SoundMask( const CBaseEntity *entity, int usual );
// "squad_capability": whether the leader may take the recruit, sameClass: both have the same class
bool EntityTemplates_SquadMayJoin( const CBaseEntity *leader, const CBaseEntity *recruit, bool sameClass );
void EntityTemplates_CollisionBox( CBaseEntity *entity );	// "collision_box", after SetObjectCollisionBox
int EntityTemplates_GrappleSize( const CBaseEntity *entity );	// "size_for_grapple", -1 without
int EntityTemplates_HitgroupBlood( const CBaseEntity *entity, int hitgroup, int usual );
// "take_damage": changes the damage, false if there is none
// "trace_attack" rules: whether the template of the entity has some, and applying them to one hit
// "pain" of the template: whether the monster may cry out now, true without such rules
bool EntityTemplates_PainSound( class CBaseMonster *self, float damage );
// "passive_regeneration" of the template, called from the think of a monster
void EntityTemplates_Regenerate( class CBaseMonster *self );
bool EntityTemplates_ReplacesTraceAttack( CBaseEntity *self );
bool EntityTemplates_TraceAttack( CBaseEntity *self, entvars_t *pevAttacker, float &damage, const Vector &direction, TraceResult *ptr, int &bitsDamageType, bool &noBlood );
bool EntityTemplates_TakeDamage( CBaseEntity *self, entvars_t *pevInflictor, entvars_t *pevAttacker, float &damage, int &bitsDamageType );
// "active_regeneration": whether the monster starts it now, the sequence it plays ("" for none)
// and one think of it, false as soon as it has to end
bool EntityTemplates_WantsRegeneration( class CBaseMonster *self );
const char *EntityTemplates_RegenerationSequence( class CBaseMonster *self );
bool EntityTemplates_ActiveRegeneration( class CBaseMonster *self );
// "equipment_drop" of the template instead of the usual weapon, once; false: the template has none.
// "gunPosition" may be NULL. "loot_drop" is what falls out of a dead monster besides.
bool EntityTemplates_DropEquipment( class CBaseMonster *self, const Vector *gunPosition );
void EntityTemplates_DropLoot( class CBaseMonster *self, bool gibbed );
// "power_shield" of the template: the part of a hit that the shield takes, the blood of a hit (true: none) and charging
void EntityTemplates_ShieldTakeDamage( class CBaseMonster *self, entvars_t *pevInflictor, entvars_t *pevAttacker, float &damage, int bitsDamageType );
bool EntityTemplates_ShieldTraceAttack( class CBaseMonster *self, const Vector &point );
void EntityTemplates_RechargeShield( class CBaseMonster *self );
// "cloaking" of the template, called from the think of a monster
void EntityTemplates_Cloak( class CBaseMonster *self );
// "children": what an entity creates, not spawned yet; without the property an entity of the given class
CBaseEntity *EntityTemplates_CreateChild( CBaseEntity *owner, const char *defaultClass );
// the same, spawned at a place; pentOwner becomes pev->owner
CBaseEntity *EntityTemplates_SpawnChild( CBaseEntity *owner, const char *defaultClass, const Vector &origin, const Vector &angles, edict_t *pentOwner = nullptr );
void EntityTemplates_PrecacheChildren( CBaseEntity *owner, const char *defaultClass );

// "pickup": what a player sees and hears who takes the item
struct template_pickup_t
{
	std::string	hudSprite;		// instead of the class name in the history of the HUD
	std::string	suitSentence;	// instead of that of the item
	float		suitSentenceInterval = -1.0f;	// seconds until it may be said again
};
const template_pickup_t *EntityTemplates_Pickup( const CBaseEntity *item );	// NULL: nothing of its own
char EntityTemplates_Material( const CBaseEntity *entity );	// "material", 0 without it

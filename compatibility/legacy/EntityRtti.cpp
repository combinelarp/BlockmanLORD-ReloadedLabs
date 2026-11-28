// 2020 RTTI definitions for the entity hierarchy.
//
// The original split these out of the logic library: the client had its own
// RTTI file, and the server provided
// server/src/Blockman/Entity/sEntityRtti.cpp. The target logic library only
// ships TileEntityRTTI.cpp, so linking any entity pulls in undefined
// `rtti<Class>` statics. These definitions are copied verbatim from the 2020
// server file for every class that exists in the imported logic tree.
#include "RTTI.h"

#include "Entity/Entity.h"
#include "Entity/EntityActorCannon.h"
#include "Entity/EntityActorNpc.h"
#include "Entity/EntityAircraft.h"
#include "Entity/EntityArrow.h"
#include "Entity/EntityBird.h"
#include "Entity/EntityBlockman.h"
#include "Entity/EntityBlockmanEmpty.h"
#include "Entity/EntityBuildNpc.h"
#include "Entity/EntityBullet.h"
#include "Entity/EntityBulletin.h"
#include "Entity/EntityCreature.h"
#include "Entity/EntityCreatureBullet.h"
#include "Entity/EntityDecoration.h"
#include "Entity/EntityFireball.h"
#include "Entity/EntityFishHook.h"
#include "Entity/EntityFloatingMount.h"
#include "Entity/EntityFlyingMount.h"
#include "Entity/EntityGrenade.h"
#include "Entity/EntityItem.h"
#include "Entity/EntityLandNpc.h"
#include "Entity/EntityLiving.h"
#include "Entity/EntityLivingBase.h"
#include "Entity/EntityMerchant.h"
#include "Entity/EntityPlayer.h"
#include "Entity/EntityPotion.h"
#include "Entity/EntityRankNpc.h"
#include "Entity/EntityRobot.h"
#include "Entity/EntitySessionNpc.h"
#include "Entity/EntitySkillThrowable.h"
#include "Entity/EntitySnowball.h"
#include "Entity/EntityTNTPrimed.h"
#include "Entity/EntityTNTThrowable.h"
#include "Entity/EntityThrowable.h"
#include "Entity/EntityVehicle.h"
#include "Entity/EntityXPOrb.h"

namespace BLOCKMAN
{
	RTTI_IMPLEMENT_BASE(Entity, ENTITY_CLASS_ENTITY)
	RTTI_IMPLEMENT(EntityPotion, ENTITY_CLASS_POTION, EntityThrowable)
	RTTI_IMPLEMENT(EntityArrow, ENTITY_CLASS_ARROW, Entity)
	RTTI_IMPLEMENT(EntityBullet, ENTITY_CLASS_BULLET, Entity)
	RTTI_IMPLEMENT(EntityItem, ENTITY_CLASS_ITEM, Entity)
	RTTI_IMPLEMENT(EntityXPOrb, ENTITY_CLASS_XPORB, Entity)
	RTTI_IMPLEMENT(EntityLivingBase, ENTITY_CLASS_LIVING_BASE, Entity)
	RTTI_IMPLEMENT(EntityLiving, ENTITY_CLASS_LIVING, EntityLivingBase)
	RTTI_IMPLEMENT(EntityPlayer, ENTITY_CLASS_PLAYER, EntityLivingBase)
	RTTI_IMPLEMENT(EntityThrowable, ENTITY_CLASS_THROWABLE, Entity)
	RTTI_IMPLEMENT(EntitySnowball, ENTITY_CLASS_SNOWBALL, EntityThrowable)
	RTTI_IMPLEMENT(EntityTNTPrimed, ENTITY_CLASS_TNT_PRIMED, Entity)
	RTTI_IMPLEMENT(EntityTNTThrowable, ENTITY_CLASS_TNT_THROWABLE, EntityThrowable)
	RTTI_IMPLEMENT(EntityMerchant, ENTITY_CLASS_MERCHANT, Entity)
	RTTI_IMPLEMENT(EntityGrenade, ENTITY_CLASS_GRENADE, EntityThrowable)
	RTTI_IMPLEMENT(EntityVehicle, ENTITY_CLASS_VEHICLE, Entity)
	RTTI_IMPLEMENT(EntityRankNpc, ENTITY_CLASS_RANK_NPC, Entity)
	RTTI_IMPLEMENT(EntityAircraft, ENTITY_CLASS_AIRCRAFT, Entity)
	RTTI_IMPLEMENT(EntityActorNpc, ENTITY_CLASS_ACTOR_NPC, Entity)
	RTTI_IMPLEMENT(EntitySessionNpc, ENTITY_CLASS_SESSION_NPC, Entity)
	RTTI_IMPLEMENT(EntityCreature, ENTITY_CLASS_CREATURE, EntityLiving)
	RTTI_IMPLEMENT(EntityCreatureBullet, ENTITY_CLASS_CREATURE_BULLET, Entity)
	RTTI_IMPLEMENT(EntitySkillThrowable, ENTITY_CLASS_ITEM_SKILL, Entity)
	RTTI_IMPLEMENT(EntityBlockman, ENTITY_CLASS_BLOCKMAN, Entity)
	RTTI_IMPLEMENT(EntityBlockmanEmpty, ENTITY_CLASS_BLOCKMAN_EMPTY, EntityBlockman)
	RTTI_IMPLEMENT(EntityFireball, ENTITY_CLASS_FIRE_BALL, EntityThrowable)
	RTTI_IMPLEMENT(EntityFishHook, ENTITY_CLASS_FISHHOOK, Entity)
	RTTI_IMPLEMENT(EntityActorCannon, ENTITY_CLASS_ACTOR_CANNON, Entity)
	RTTI_IMPLEMENT(EntityBuildNpc, ENTITY_CLASS_BUILD_NPC, Entity)
	RTTI_IMPLEMENT(EntityLandNpc, ENTITY_CLASS_LAND_NPC, Entity)
	RTTI_IMPLEMENT(EntityBulletin, ENTITY_CLASS_BULLETIN, Entity)
	RTTI_IMPLEMENT(EntityBird, ENTITY_CLASS_BIRD, EntityLiving)
	RTTI_IMPLEMENT(EntityDecoration, ENTITY_CLASS_DECORATION, Entity)
	RTTI_IMPLEMENT(EntityRobot, ENTITY_CLASS_ROBOT, Entity)
	RTTI_IMPLEMENT(EntityFlyingMount, ENTITY_CLASS_FLYING_MOUNT, Entity)
	RTTI_IMPLEMENT(EntityFloatingMount, ENTITY_CLASS_FLOATING_MOUNT, Entity)
}

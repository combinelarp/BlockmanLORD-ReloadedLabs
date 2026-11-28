#pragma once

#ifndef __CORE_REGISTER_HEADER_H__
#define __CORE_REGISTER_HEADER_H__

#include "Core.h"
#include "LuaRegister/Template/LuaRegister.h"
#include "Math/IntMath.h"
#include "Item/ItemStack.h"
#include "Setting/GunSetting.h"
#include "Setting/SkillSetting.h"
#include "Setting/MultiLanTipSetting.h"
#include "Setting/MountSetting.h"
#include "Setting/LogicSetting.h"
#include "Audio/SoundManager.h"
#include "GameVersionDefine.h"
#include "Object/Time.h"
#include "Setting/LogicSetting.h"
#include "Setting/ActorSizeSetting.h"
#include "Setting/FilterWord.h"
#include "Util/CPUTimer.h"

using namespace LORD;
using namespace BLOCKMAN;
using namespace LUA_REGISTER;

_BEGIN_REGISTER_CLASS(GunSetting)
_CLASSREGISTER_AddStaticMember(isGunItem, GunSetting::isGunItem)
_END_REGISTER_CLASS()

_BEGIN_REGISTER_CLASS(MultiLanTipSetting)
_CLASSREGISTER_AddStaticMember(getMessageToLua, MultiLanTipSetting::getMessageToLua)
_END_REGISTER_CLASS()

_BEGIN_REGISTER_CLASS(EngineVersionSetting)
_CLASSREGISTER_AddStaticMember(getEngineVersion, EngineVersionSetting::getEngineVersion)
_CLASSREGISTER_AddStaticMember(canUseCmd, EngineVersionSetting::canUseCmd)
_END_REGISTER_CLASS()

_BEGIN_REGISTER_CLASS(CPUTimer)
_CLASSREGISTER_AddStaticMember(PrintResults, CPUTimer::PrintResults)
_CLASSREGISTER_AddStaticMember(SetEnabled, CPUTimer::SetEnabled)
_END_REGISTER_CLASS()


_BEGIN_REGISTER_CLASS(MountSetting)
_CLASSREGISTER_AddCtor()
_CLASSREGISTER_AddStaticMember(addSetting, MountSetting::addSetting)
_CLASSREGISTER_AddVar(id, MountSetting::id)
_CLASSREGISTER_AddVar(size, MountSetting::size)
_CLASSREGISTER_AddVar(sensitivity, MountSetting::sensitivity)
_CLASSREGISTER_AddVar(turnSpeed, MountSetting::turnSpeed)
_CLASSREGISTER_AddVar(straightenSpeed, MountSetting::straightenSpeed)
_CLASSREGISTER_AddVar(moveSpeed, MountSetting::moveSpeed)
_CLASSREGISTER_AddVar(waitStraightenTime, MountSetting::waitStraightenTime)
_CLASSREGISTER_AddVar(cameraOffset, MountSetting::cameraOffset)
_CLASSREGISTER_AddVar(cameraRotCenterOffset, MountSetting::cameraRotCenterOffset)
_CLASSREGISTER_AddVar(riderRenderOffset, MountSetting::riderRenderOffset)
_CLASSREGISTER_AddVar(riderRenderOrientation, MountSetting::riderRenderOrientation)
_CLASSREGISTER_AddVar(modelName, MountSetting::modelName)
_CLASSREGISTER_AddVar(mountBone, MountSetting::mountBone)
_CLASSREGISTER_AddVar(headTextOffset, MountSetting::headTextOffset)
_CLASSREGISTER_AddVar(maxCameraBodyAngle, MountSetting::maxCameraBodyAngle)
_CLASSREGISTER_AddVar(scale, MountSetting::scale)
_CLASSREGISTER_AddVar(rideAnimation, MountSetting::rideAnimation)
_CLASSREGISTER_AddVar(penetrateBlocks, MountSetting::penetrateBlocks)
_CLASSREGISTER_AddVar(spawnSoundId, MountSetting::spawnSoundId)
_CLASSREGISTER_AddVar(deadSoundId, MountSetting::deadSoundId)
_CLASSREGISTER_AddVar(takingSoundId, MountSetting::takingSoundId)
_CLASSREGISTER_AddVar(yOffset, MountSetting::yOffset)
_END_REGISTER_CLASS()

_BEGIN_REGISTER_CLASS(SoundSetting)
_CLASSREGISTER_AddStaticMember(getSoundSetting, SoundSetting::getSoundSetting)
_CLASSREGISTER_AddVar(nSoundId, SoundSetting::nSoundId)
_CLASSREGISTER_AddVar(bIsRepeat, SoundSetting::bIsRepeat)
_CLASSREGISTER_AddVar(fMinInterval, SoundSetting::fMinInterval)
_CLASSREGISTER_AddVar(fMaxInterval, SoundSetting::fMaxInterval)
_END_REGISTER_CLASS()

//_BEGIN_REGISTER_CLASS(Time)
//_CLASSREGISTER_AddStaticMember(Instance, Time::Instance)
//_CLASSREGISTER_AddMember(getMilliseconds, Time::getMilliseconds)
//_CLASSREGISTER_AddMember(recordMilliTime, Time::recordMilliTime)
//_CLASSREGISTER_AddMember(getMilliTimeInterval, Time::getMilliTimeInterval)
//_END_REGISTER_CLASS()

_BEGIN_REGISTER_CLASS(LogicSetting)
_CLASSREGISTER_AddStaticMember(Instance, LogicSetting::Instance)
_CLASSREGISTER_AddMember(getLordPlatform, LogicSetting::getLordPlatform)
_CLASSREGISTER_AddMember(getMaxInventorySize, LogicSetting::getMaxInventorySize)
_CLASSREGISTER_AddMember(getMaxEnderInventorySize, LogicSetting::getMaxEnderInventorySize)
_CLASSREGISTER_AddMember(isCanDamageItem, LogicSetting::isCanDamageItem)
_CLASSREGISTER_AddMember(isNeedFoodStats, LogicSetting::isNeedFoodStats)
_CLASSREGISTER_AddMember(isCanEatWhenever, LogicSetting::isCanEatWhenever)
_CLASSREGISTER_AddMember(isFoodHeal, LogicSetting::isFoodHeal)
_CLASSREGISTER_AddMember(getAttackCoefficientX, LogicSetting::getAttackCoefficientX)
_CLASSREGISTER_AddMember(getParachuteDownSpeed, LogicSetting::getParachuteDownSpeed)
_CLASSREGISTER_AddMember(getParachuteMoveSpeed, LogicSetting::getParachuteMoveSpeed)
_CLASSREGISTER_AddMember(isBreakBlockSoon, LogicSetting::isBreakBlockSoon)
_CLASSREGISTER_AddMember(isHideClouds, LogicSetting::isHideClouds)
_CLASSREGISTER_AddMember(isCanCloseChest, LogicSetting::isCanCloseChest)
_CLASSREGISTER_AddMember(isSneakShowName, LogicSetting::isSneakShowName)
_CLASSREGISTER_AddMember(getGunIsNeedBulletStatus, LogicSetting::getGunIsNeedBulletStatus)
_CLASSREGISTER_AddMember(isDisableSelectEntity, LogicSetting::isDisableSelectEntity)
_CLASSREGISTER_AddMember(getBlockDynamicAttr, LogicSetting::getBlockDynamicAttr)
_CLASSREGISTER_AddMember(getToolItemDynamicAttr, LogicSetting::getToolItemDynamicAttr)
_CLASSREGISTER_AddMember(getSkillItemSetting, LogicSetting::getSkillItemSetting)
_CLASSREGISTER_AddMember(getGunPluginSetting, LogicSetting::getGunPluginSetting)
_CLASSREGISTER_AddMember(getBulletClipPluginSetting, LogicSetting::getBulletClipPluginSetting)
_CLASSREGISTER_AddMember(getHideArmor, LogicSetting::getHideArmor)
_CLASSREGISTER_AddMember(getMaxChangeInChunk, LogicSetting::getMaxChangeInChunk)
_CLASSREGISTER_AddMember(isSeparateCameraControl, LogicSetting::isSeparateCameraControl)
_CLASSREGISTER_AddMember(getUseLocalScaleInHand, LogicSetting::getUseLocalScaleInHand)
_CLASSREGISTER_AddMember(getGameWeather, LogicSetting::getGameWeather)
_CLASSREGISTER_AddMember(canPlayGameSound, LogicSetting::canPlayGameSound)
_CLASSREGISTER_AddMember(getEntityItemLife, LogicSetting::getEntityItemLife)
_CLASSREGISTER_AddMember(getShowGunEffectWithSingleStatus, LogicSetting::getShowGunEffectWithSingleStatus)
_CLASSREGISTER_AddMember(getGameType, LogicSetting::getGameType)
_CLASSREGISTER_AddMember(getAllowHeadshotStatus, LogicSetting::getAllowHeadshotStatus)
_CLASSREGISTER_AddMember(getAutoShootEnable, LogicSetting::getAutoShootEnable)
_CLASSREGISTER_AddMember(getThirdPersonDistance, LogicSetting::getThirdPersonDistance)
_CLASSREGISTER_AddMember(getQuicklyBuildBlockCost, LogicSetting::getQuicklyBuildBlockCost)
_CLASSREGISTER_AddMember(getQuicklyBuildBlockNum, LogicSetting::getQuicklyBuildBlockNum)
_CLASSREGISTER_AddMember(getSwordBreakBlock, LogicSetting::getSwordBreakBlock)
_CLASSREGISTER_AddMember(getToolDurable, LogicSetting::getToolDurable)
_CLASSREGISTER_AddMember(getRenderYawThreshold, LogicSetting::getRenderYawThreshold)
_CLASSREGISTER_AddMember(getRenderYawScale, LogicSetting::getRenderYawScale)
_CLASSREGISTER_AddMember(getDeathAnimEffect, LogicSetting::getDeathAnimEffect)
_CLASSREGISTER_AddMember(isEnableIndie, LogicSetting::isEnableIndie)
_CLASSREGISTER_AddMember(isUseMovingEnderChest, LogicSetting::isUseMovingEnderChest)
_END_REGISTER_CLASS()

_BEGIN_REGISTER_CLASS(ActorSize)
_CLASSREGISTER_AddVar(width, ActorSize::width)
_CLASSREGISTER_AddVar(length, ActorSize::length)
_CLASSREGISTER_AddVar(height, ActorSize::height)
_CLASSREGISTER_AddVar(scale, ActorSize::scale)
_END_REGISTER_CLASS()

_BEGIN_REGISTER_CLASS(ActorSizeSetting)
_CLASSREGISTER_AddStaticMember(getActorSize, ActorSizeSetting::getActorSize)
_END_REGISTER_CLASS()

_BEGIN_REGISTER_CLASS(FilterWord)
_CLASSREGISTER_AddStaticMember(getReplaceContent, FilterWord::getReplaceContent)
_END_REGISTER_CLASS()

#endif
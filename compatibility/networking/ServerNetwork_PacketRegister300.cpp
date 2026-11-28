#include "ServerNetwork.h"
#include "Network/protocol/AutoRegisterPacketS2C.h"
#include "Network/protocol/S2CPackets3.h"
#include "Network/protocol/S2CPackets4.h"

void ServerNetwork::registerPacket300(AutoRegisterS2C& pRegister) 
{
	// Register S2C packets in range [200, 300)
	// This covers packets from S2CPackets3.h and S2CPackets4.h
	pRegister.autoRegister<S2CPacketType(200), S2CPacketType(300)>();
	// Explicitly register key packets that the 2023 client expects
	// S2CPacketUpdateManor (pid 148)
	pRegister.realRegister<S2CPacketType(148), S2CPacketUpdateManor>();
	// S2CPacketUpdateRealTimeRankInfo (pid 125)
	pRegister.realRegister<S2CPacketType(125), S2CPacketUpdateRealTimeRankInfo>();
	// S2CPacketUpdateGameMonsterInfo (pid 126)
	pRegister.realRegister<S2CPacketType(126), S2CPacketUpdateGameMonsterInfo>();
	// S2CPacketUpdateBossBloodStrip (pid 127)
	pRegister.realRegister<S2CPacketType(127), S2CPacketUpdateBossBloodStrip>();
	// S2CPacketSwitchablePropsData (pid 128)
	pRegister.realRegister<S2CPacketType(128), S2CPacketSwitchablePropsData>();
	// S2CPacketUpgradePropsData (pid 129)
	pRegister.realRegister<S2CPacketType(129), S2CPacketUpgradePropsData>();
	// S2CPacketPersonalShopTip (pid 130)
	pRegister.realRegister<S2CPacketType(130), S2CPacketPersonalShopTip>();
	// S2CPacketCreateHouseFromSchematic (pid 131)
	pRegister.realRegister<S2CPacketType(131), S2CPacketCreateHouseFromSchematic>();
	// S2CPacketSyncEntityCreature (pid 132)
	pRegister.realRegister<S2CPacketType(132), S2CPacketSyncEntityCreature>();
	// S2CPacketSyncCreatureEntityAction (pid 133)
	pRegister.realRegister<S2CPacketType(133), S2CPacketSyncCreatureEntityAction>();
	// S2CPacketEntitySpeedLevel (pid 134)
	pRegister.realRegister<S2CPacketType(134), S2CPacketEntitySpeedLevel>();
	// S2CPacketPlayerExpInfo (pid 135)
	pRegister.realRegister<S2CPacketType(135), S2CPacketPlayerExpInfo>();
	// S2CPacketShowUpgradeResourceUI (pid 142)
	pRegister.realRegister<S2CPacketType(142), S2CPacketShowUpgradeResourceUI>();
	// S2CPacketUpdateBasementLife (pid 143)
	pRegister.realRegister<S2CPacketType(143), S2CPacketUpdateBasementLife>();
	// S2CPacketCustomTipMsg (pid 144)
	pRegister.realRegister<S2CPacketType(144), S2CPacketCustomTipMsg>();
	// S2CPacketEntityPlayerOccupation (pid 145)
	pRegister.realRegister<S2CPacketType(145), S2CPacketEntityPlayerOccupation>();
	// S2CPacketTeamResourcesUpdate (pid 169)
	pRegister.realRegister<S2CPacketType(169), S2CPacketTeamResourcesUpdate>();
	// S2CPacketActorNpcContent (pid 170)
	pRegister.realRegister<S2CPacketType(170), S2CPacketActorNpcContent>();
	// S2CPacketBuildProgress (pid 171)
	pRegister.realRegister<S2CPacketType(171), S2CPacketBuildProgress>();
	// S2CPacketEnchantmentPropsData (pid 172)
	pRegister.realRegister<S2CPacketType(172), S2CPacketEnchantmentPropsData>();
	// S2CPacketPersonalSuperPropsData (pid 173)
	pRegister.realRegister<S2CPacketType(173), S2CPacketPersonalSuperPropsData>();
	// S2CPacketEnableMovement (pid 174)
	pRegister.realRegister<S2CPacketType(174), S2CPacketEnableMovement>();
	// S2CPacketConsumeCoinTip (pid 175)
	pRegister.realRegister<S2CPacketType(175), S2CPacketConsumeCoinTip>();
	// S2CPacketSuperPropsData (pid 176)
	pRegister.realRegister<S2CPacketType(176), S2CPacketSuperPropsData>();
	// S2CPacketSuperShopTip (pid 177)
	pRegister.realRegister<S2CPacketType(177), S2CPacketSuperShopTip>();
	// S2CPacketChangeDefense (pid 178)
	pRegister.realRegister<S2CPacketType(178), S2CPacketChangeDefense>();
	// S2CPacketChangeAttack (pid 179)
	pRegister.realRegister<S2CPacketType(179), S2CPacketChangeAttack>();
	// S2CPacketSyncPlayerSpecialJump (pid 210)
	pRegister.realRegister<S2CPacketType(210), S2CPacketSyncPlayerSpecialJump>();
}
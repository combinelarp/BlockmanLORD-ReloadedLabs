#include "ServerNetwork.h"
#include "Network/protocol/AutoRegisterPacketS2C.h"
#include "Network/protocol/S2CPackets4.h"
#include "Network/protocol/S2CPackets5.h"

void ServerNetwork::registerPacket400(AutoRegisterS2C& pRegister) 
{
	// Register S2C packets in range [300, ProtocolEnd)
	// This covers packets from S2CPackets4.h and S2CPackets5.h
	pRegister.autoRegister<S2CPacketType(300), S2CPacketType::ProtocolEnd>();
	// Explicitly register key packets that the 2023 client expects
	// S2CPacketSyncPlayerSprintChanged (pid 358)
	pRegister.realRegister<S2CPacketType(358), S2CPacketSyncPlayerSprintChanged>();
	// S2CPacketShowFlotTip (pid 335)
	pRegister.realRegister<S2CPacketType(335), S2CPacketShowFlotTip>();
	// S2CPacketSyncBlockFortManorInfo (pid 334)
	pRegister.realRegister<S2CPacketType(334), S2CPacketSyncBlockFortManorInfo>();
	// S2CPacketSyncBlockFortManorManager (pid 336)
	pRegister.realRegister<S2CPacketType(336), S2CPacketSyncBlockFortManorManager>();
	// S2CPacketSyncBlockFortPlayerInfo (pid 337)
	pRegister.realRegister<S2CPacketType(337), S2CPacketSyncBlockFortPlayerInfo>();
	// S2CPacketSyncBlockFortStore (pid 338)
	pRegister.realRegister<S2CPacketType(338), S2CPacketSyncBlockFortStore>();
	// S2CPacketUpdateBlockFortItems (pid 339)
	pRegister.realRegister<S2CPacketType(339), S2CPacketUpdateBlockFortItems>();
	// S2CPacketShowBlockFortBuildingInfo (pid 340)
	pRegister.realRegister<S2CPacketType(340), S2CPacketShowBlockFortBuildingInfo>();
	// S2CPacketSyncBlockCityArchive (pid 341)
	pRegister.realRegister<S2CPacketType(341), S2CPacketSyncBlockCityArchive>();
	// S2CPacketSyncBlockCityManorArea (pid 342)
	pRegister.realRegister<S2CPacketType(342), S2CPacketSyncBlockCityManorArea>();
	// S2CPacketSetPlayerElevator (pid 343)
	pRegister.realRegister<S2CPacketType(343), S2CPacketSetPlayerElevator>();
	// S2CPacketSyncBlockCityPackTab (pid 344)
	pRegister.realRegister<S2CPacketType(344), S2CPacketSyncBlockCityPackTab>();
	// S2CPacketSyncBlockCityElevatorArea (pid 345)
	pRegister.realRegister<S2CPacketType(345), S2CPacketSyncBlockCityElevatorArea>();
	// S2CPacketSyncBlockCityHouseShop (pid 346)
	pRegister.realRegister<S2CPacketType(346), S2CPacketSyncBlockCityHouseShop>();
	// S2CPacketSyncBlockCityWeekReward (pid 347)
	pRegister.realRegister<S2CPacketType(347), S2CPacketSyncBlockCityWeekReward>();
	// S2CPacketDBDataReady (pid 348)
	pRegister.realRegister<S2CPacketType(348), S2CPacketDBDataReady>();
	// S2CPacketSyncCreatureTargetId (pid 349)
	pRegister.realRegister<S2CPacketType(349), S2CPacketSyncCreatureTargetId>();
	// S2CPacketSyncBindEntity (pid 350)
	pRegister.realRegister<S2CPacketType(350), S2CPacketSyncBindEntity>();
	// S2CPacketSyncUnbindEntity (pid 351)
	pRegister.realRegister<S2CPacketType(351), S2CPacketSyncUnbindEntity>();
	// S2CPacketSyncEntityConnection (pid 352)
	pRegister.realRegister<S2CPacketType(352), S2CPacketSyncEntityConnection>();
	// S2CPacketRemoveSimpleEffect (pid 353)
	pRegister.realRegister<S2CPacketType(353), S2CPacketRemoveSimpleEffect>();
	// S2CPacketOpenCraftTable (pid 354)
	pRegister.realRegister<S2CPacketType(354), S2CPacketOpenCraftTable>();
	// S2CPacketSyncUserRelation (pid 356)
	pRegister.realRegister<S2CPacketType(356), S2CPacketSyncUserRelation>();
	// S2CPacketSyncGameWeather (pid 357)
	pRegister.realRegister<S2CPacketType(357), S2CPacketSyncGameWeather>();
}
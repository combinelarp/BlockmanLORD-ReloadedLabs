#include "ServerNetwork.h"
#include "Network/protocol/AutoRegisterPacketS2C.h"
#include "Network/protocol/S2CPackets2.h"
#include "Network/protocol/S2CPackets3.h"

void ServerNetwork::registerPacket200(AutoRegisterS2C& pRegister)
{
	// Register S2C packets in range [100, 200)
	// This covers packets from S2CPackets2.h and S2CPackets3.h
	pRegister.autoRegister<S2CPacketType(100), S2CPacketType(200)>();
	// Explicitly register key packets that the 2023 client expects
	// S2CPacketGameInfo (pid 15)
	pRegister.realRegister<S2CPacketType(15), S2CPacketGameInfo>();
	// S2CPacketPlayerInventory (pid 40)
	pRegister.realRegister<S2CPacketType(40), S2CPacketPlayerInventory>();
	// S2CPacketChestInventory (pid 46)
	pRegister.realRegister<S2CPacketType(46), S2CPacketChestInventory>();
	// S2CPacketUpdateChestInventory (pid 153)
	pRegister.realRegister<S2CPacketType(153), S2CPacketUpdateChestInventory>();
	// S2CPacketSpawnMob (pid 28)
	pRegister.realRegister<S2CPacketType(28), S2CPacketSpawnMob>();
	// S2CPacketSpawnPlayer (pid 26)
	pRegister.realRegister<S2CPacketType(26), S2CPacketSpawnPlayer>();
	// S2CPacketRemoveEntity (pid 29)
	pRegister.realRegister<S2CPacketType(29), S2CPacketRemoveEntity>();
	// S2CPacketChangeItemInHand (pid 38)
	pRegister.realRegister<S2CPacketType(38), S2CPacketChangeItemInHand>();
	// S2CPacketChangeCurrentItem (pid 39)
	pRegister.realRegister<S2CPacketType(39), S2CPacketChangeCurrentItem>();
	// S2CPacketEquipArmors (pid 35)
	pRegister.realRegister<S2CPacketType(35), S2CPacketEquipArmors>();
	// S2CPacketUnequipArmor (pid 36)
	pRegister.realRegister<S2CPacketType(36), S2CPacketUnequipArmor>();
	// S2CPacketDestroyArmor (pid 37)
	pRegister.realRegister<S2CPacketType(37), S2CPacketDestroyArmor>();
}
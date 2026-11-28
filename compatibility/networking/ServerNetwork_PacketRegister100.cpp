#include "ServerNetwork.h"
#include "Network/protocol/AutoRegisterPacketS2C.h"
#include "Network/protocol/S2CPackets1.h"
#include "Network/protocol/S2CPackets2.h"
#include "Network/protocol/S2CPackets3.h"
#include "Network/protocol/S2CPackets4.h"
#include "Network/protocol/S2CPackets5.h"

void ServerNetwork::registerPacket100(AutoRegisterS2C& pRegister) 
{
	// Register S2C packets in range [0, 100)
	// This covers packets from S2CPackets1.h and part of S2CPackets2.h
	pRegister.autoRegister<S2CPacketType::ProtocolBegin, S2CPacketType(100)>();
	// Explicitly register key packets that the 2023 client expects
	// S2CPacketDebugString (pid 69)
	pRegister.realRegister<S2CPacketType(69), S2CPacketDebugString>();
	// S2CPacketUserAttr (pid 68)
	pRegister.realRegister<S2CPacketType(68), S2CPacketUserAttr>();
	// S2CPacketEntityHeadRotation (pid 24)
	pRegister.realRegister<S2CPacketType(24), S2CPacketEntityHeadRotation>();
	// S2CPacketEntityMovement (pid 21)
	pRegister.realRegister<S2CPacketType(21), S2CPacketEntityMovement>();
	// S2CPacketEntityTeleport (pid 22)
	pRegister.realRegister<S2CPacketType(22), S2CPacketEntityTeleport>();
	// S2CPacketEntityVelocity (pid 23)
	pRegister.realRegister<S2CPacketType(23), S2CPacketEntityVelocity>();
}
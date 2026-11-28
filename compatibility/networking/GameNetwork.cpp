/********************************************************************
filename:  GameNetwork.cpp
purpose:   RakNet game-server network layer for the BlockmanLORD GameServer.
*********************************************************************/
#include "GameNetwork.hpp"

#include "Core.h"
#include "Network/RaknetInstance.h"
#include "Network/protocol/DataPacket.h"
#include "Network/protocol/DataPacketFactory.h"
#include "Network/protocol/C2SPackets.h"
#include "Network/protocol/AutoRegisterPacketC2S.h"
#include "Network/protocol/S2CPackets1.h"
#include "Network/protocol/S2CPackets2.h"
#include "Network/protocol/S2CPackets3.h"
#include "Network/protocol/S2CPackets4.h"
#include "Network/protocol/S2CPackets5.h"
#include "Network/protocol/PacketDefine.h"
#include "Network/NetworkDefine.h"
#include "Script/Setting/ScriptSetting.h"
#include "GameCmdMgr.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <string>
#include <typeinfo>
#include <unordered_map>
#include <vector>

#include "Network/protocol/S2CPackets2.h"
#include "Network/protocol/S2CPackets3.h"
#include "Network/protocol/S2CPackets4.h"
#include "Network/protocol/S2CPackets5.h"
#include "Network/protocol/S2CPackets1.h"

namespace blord::compat
{

struct GameNetwork::Impl
{
	// One entry per logged in client. entityId is handed out on login and is
	// what SpawnPlayer, UserAttr and the chat speaker id refer to.
	struct PlayerEntry
	{
		std::string name;
		std::uint64_t platformUserId = 0;
		int entityId = 0;
		int entityState = 7;

		// Latest known position, fixed point (world * 32) like the S2C movement
		// packets. last* is the position the other clients were last told about,
		// because S2CPacketEntityMovement carries deltas, not absolute values.
		int posX32 = 0;
		int posY32 = 64 * 32;
		int posZ32 = 0;
		int lastX32 = 0;
		int lastY32 = 64 * 32;
		int lastZ32 = 0;
		float yaw = 0.0f;
		float pitch = 0.0f;
		bool loggedMovement = false;
		int relayedCount = 0;
		// The 2023 client loads its world after the login packet burst, so any
		// SpawnPlayer sent during login is dropped. The first movement packet a
		// session sends proves the world is up, so the player list is re-synced
		// then (and again whenever the client re-enters the world).
		bool spawnsSynced = false;
		int movementUpdates = 0;
	};

	std::shared_ptr<RaknetInstance> raknet;
	std::map<std::uint16_t, GameNetwork::PacketHandler> handlers;
	std::mutex handlersMutex;
	std::unordered_map<std::uint64_t, PlayerEntry> players;  // rakssid -> player
	std::unordered_map<std::uint16_t, int> pidCounts;        // C2S pid -> packets seen
	int nextEntityId = 1;
	int maxPlayers = 500;
};

namespace
{

// S2CPacketSpawnPlayer (pid 26): creates the player entity on the client and
// registers it in its player cache.
std::shared_ptr<S2CPacketSpawnPlayer> makeSpawnPlayerPacket(
	const std::string& name, std::uint64_t platformUserId, int entityId,
	int posX32, int posY32, int posZ32, float yaw, float pitch)
{
	auto packet = std::make_shared<S2CPacketSpawnPlayer>();
	packet->m_entityID = entityId;
	packet->m_name = LORD::String(name.c_str());
	packet->m_showName = LORD::String(name.c_str());
	packet->m_posX = posX32;
	packet->m_posY = posY32;
	packet->m_posZ = posZ32;
	packet->m_yaw = yaw;
	packet->m_pitch = pitch;
	packet->m_sex = 1;
	packet->m_vip = 0;
	packet->m_teamId = 0;
	packet->m_teamName = LORD::String("");
	packet->m_platformUserId = platformUserId;
	packet->m_defaultIdle = 0;
	packet->m_SpYawRadian = 0.0f;
	packet->m_holdItemActor = LORD::String("");
	packet->m_invisible = false;
	packet->m_isSpYaw = false;
	packet->m_isNamePerspective = false;
	packet->m_isConcealPower = false;
	return packet;
}

// S2CPacketUserAttr (pid 68): appearance of one player entity.
std::shared_ptr<S2CPacketUserAttr> makeUserAttrPacket(int entityId)
{
	auto userAttr = std::make_shared<S2CPacketUserAttr>();
	userAttr->entityId = entityId;
	userAttr->faceId = 03;
	userAttr->hairId = 01;
	userAttr->topsId = 4;
	userAttr->pantsId = 2;
	userAttr->shoesId = 32;
	userAttr->glassesId = 0;
	userAttr->scarfId = 0;
	userAttr->wingId = 0;
	userAttr->hatId = 0;
	userAttr->decoratehatId = 0;
	userAttr->armId = 0;
	userAttr->tailId = 0;
	userAttr->extrawingId = 0;
	userAttr->footHaloId = 0;
	userAttr->backEffectId = 0;
	userAttr->crownId = 0;
	userAttr->bagId = 0;
	userAttr->headEffectId = 0;
	userAttr->skinColor.r = 0;
	userAttr->skinColor.g = 0;
	userAttr->skinColor.b = 0;
	userAttr->skinColor.a = 0;
	userAttr->defaultIdle = 0;
	userAttr->selectableActions.clear();
	userAttr->suitsId.clear();
	userAttr->scale = static_cast<real32>(1.0f);
	userAttr->holdItemId = 0;
	userAttr->holdItemActor = "";
	userAttr->commonData = "";
	userAttr->privilegeId = 0;
	return userAttr;
}

// S2CPacketUserIn (pid 48): adds a player to the client's Users list, which is
// what Settings > Players renders (UserManager::addUser in the client).
std::shared_ptr<S2CPacketUserIn> makeUserInPacket(
	const std::string& name, std::uint64_t platformUserId, int curPlayer, int maxPlayer)
{
	auto packet = std::make_shared<S2CPacketUserIn>();
	packet->m_platformUserId = platformUserId;
	packet->m_nickName = LORD::String(name.c_str());
	packet->m_teamId = 0;
	packet->m_teamName = LORD::String("");
	packet->m_curPlayer = curPlayer;
	packet->m_maxPlayer = maxPlayer;
	packet->m_vip = 0;
	packet->m_sex = 1;
	packet->m_picUrl = LORD::String("");
	packet->m_country = LORD::String("");
	packet->m_lang = LORD::String("");
	return packet;
}

} // namespace

GameNetwork::GameNetwork() = default;
GameNetwork::~GameNetwork()
{
	close();
}

bool GameNetwork::listen(const std::string& ip, std::uint16_t port, int maxSessions)
{
	close();

	m_impl = std::make_unique<Impl>();
	m_impl->raknet = std::make_shared<RaknetInstance>(ip.c_str(), port);
	m_impl->maxPlayers = maxSessions;

	// Register every defined C2S packet type with the factory so that
	// RaknetInstance::handleNormalData can decode incoming packets into
	// the right C2SPacket subclass (e.g. C2SPacketLogin for pid 2).
	// 
	// NOTE: The 2023 client uses different packet IDs and formats than 2020.
	// We exclude certain packet IDs that are known to be incompatible and
	// handle them with custom decoders instead.
	AutoRegisterC2S autoReg;
	// Don't auto-register packet IDs that have different meanings in 2023:
	// - Packet 5 (UpdateBlockChunks in 2020, different in 2023)
	// - Packet 8 (VehicleMovement in 2020, PlayerMovement in 2023)
	// We'll register custom handlers for these below.
	autoReg.autoRegister<C2SPacketType::ProtocolBegin>();
	autoReg.autoRegister<C2SPacketType::None>();
	autoReg.autoRegister<C2SPacketType::Login>();
	autoReg.autoRegister<C2SPacketType::Logout>();
	autoReg.autoRegister<C2SPacketType::ClientReady>();
	autoReg.autoRegister<C2SPacketType::Attack>();
	autoReg.autoRegister<C2SPacketType::Animate>();
	autoReg.autoRegister<C2SPacketType::PlayerMovement>();  // pid 7 in the 2020 logic
	autoReg.autoRegister<C2SPacketType::Rebirth>();
	autoReg.autoRegister<C2SPacketType::PlayerAction>();
	autoReg.autoRegister<C2SPacketType::CraftWithCraftingTable>();
	autoReg.autoRegister<C2SPacketType::CraftWithHand>();
	autoReg.autoRegister<C2SPacketType::SwapItemPosition>();
	autoReg.autoRegister<C2SPacketType::DropItemPosition>();
	autoReg.autoRegister<C2SPacketType::EquipArmor>();
	autoReg.autoRegister<C2SPacketType::UnequipArmor>();
	autoReg.autoRegister<C2SPacketType::ChangeItemInHand>();
	autoReg.autoRegister<C2SPacketType::ChangeCurrentItem>();
	autoReg.autoRegister<C2SPacketType::UseItem>();
	autoReg.autoRegister<C2SPacketType::StartBreakBlock>();
	autoReg.autoRegister<C2SPacketType::AbortBreakBlock>();
	autoReg.autoRegister<C2SPacketType::FinishBreakBlock>();
	autoReg.autoRegister<C2SPacketType::PlaceBlock>();
	autoReg.autoRegister<C2SPacketType::ChatMessageString>();
	autoReg.autoRegister<C2SPacketType::ChatMessageTranslation>();
	autoReg.autoRegister<C2SPacketType::ActivateBlock>();
	autoReg.autoRegister<C2SPacketType::ExchangeItemStack>();
	autoReg.autoRegister<C2SPacketType::UseProp>();
	autoReg.autoRegister<C2SPacketType::Ping>();
	autoReg.autoRegister<C2SPacketType::LaunchArrow>();
	autoReg.autoRegister<C2SPacketType::LaunchBullet>();
	autoReg.autoRegister<C2SPacketType::SpawnVehicle>();
	autoReg.autoRegister<C2SPacketType::GunFireResult>();
	autoReg.autoRegister<C2SPacketType::CloseContainer>();
	autoReg.autoRegister<C2SPacketType::UseThrowableItem>();
	autoReg.autoRegister<C2SPacketType::SplashPotion>();
	autoReg.autoRegister<C2SPacketType::SetFlying>();
	autoReg.autoRegister<C2SPacketType::BuyCommodity>();
	autoReg.autoRegister<C2SPacketType::TakeVehicle>();
	autoReg.autoRegister<C2SPacketType::GunShootTarget>();
	autoReg.autoRegister<C2SPacketType::ReloadBullet>();
	autoReg.autoRegister<C2SPacketType::BuyGoods>();
	autoReg.autoRegister<C2SPacketType::SelectRole>();
	autoReg.autoRegister<C2SPacketType::BuyVehicle>();
	autoReg.autoRegister<C2SPacketType::LockVehicle>();
	autoReg.autoRegister<C2SPacketType::VehicleAction>();
	autoReg.autoRegister<C2SPacketType::BuyRespawn>();
	autoReg.autoRegister<C2SPacketType::GoNpcMerchant>();
	autoReg.autoRegister<C2SPacketType::ClickTeleport>();
	autoReg.autoRegister<C2SPacketType::ChangeClothes>();
	autoReg.autoRegister<C2SPacketType::RestClothes>();
	autoReg.autoRegister<C2SPacketType::FriendOperation>();
	autoReg.autoRegister<C2SPacketType::SetParachute>();
	autoReg.autoRegister<C2SPacketType::SkillType>();
	autoReg.autoRegister<C2SPacketType::ChangePlayerActor>();
	autoReg.autoRegister<C2SPacketType::ClickChangeActor>();
	autoReg.autoRegister<C2SPacketType::CameraLockMovement>();
	autoReg.autoRegister<C2SPacketType::CameraLock>();
	autoReg.autoRegister<C2SPacketType::PickUpItemPay>();
	autoReg.autoRegister<C2SPacketType::AttackActorNpc>();
	autoReg.autoRegister<C2SPacketType::GetManor>();
	autoReg.autoRegister<C2SPacketType::SellManor>();
	autoReg.autoRegister<C2SPacketType::UpgradeManor>();
	autoReg.autoRegister<C2SPacketType::BuyHouse>();
	autoReg.autoRegister<C2SPacketType::BuyFurniture>();
	autoReg.autoRegister<C2SPacketType::DeleteManorMessage>();
	autoReg.autoRegister<C2SPacketType::BuildHouse>();
	autoReg.autoRegister<C2SPacketType::PutFurniture>();
	autoReg.autoRegister<C2SPacketType::RecycleFurniture>();
	autoReg.autoRegister<C2SPacketType::ManorTeleport>();
	autoReg.autoRegister<C2SPacketType::CallOnManor>();
	autoReg.autoRegister<C2SPacketType::GiveRose>();
	autoReg.autoRegister<C2SPacketType::RequestUpdateRealTimeRank>();
	autoReg.autoRegister<C2SPacketType::BuySwitchableProp>();
	autoReg.autoRegister<C2SPacketType::BuyUpgradeProp>();
	autoReg.autoRegister<C2SPacketType::AttackCreatureEntity>();
	autoReg.autoRegister<C2SPacketType::UpgradeResource>();
	autoReg.autoRegister<C2SPacketType::WatchRespawn>();
	autoReg.autoRegister<C2SPacketType::MovementInput>();
	autoReg.autoRegister<C2SPacketType::SendJumpChanged>();
	autoReg.autoRegister<C2SPacketType::SendPlayerRotation>();
	autoReg.autoRegister<C2SPacketType::SendDownChanged>();
	autoReg.autoRegister<C2SPacketType::NeedUpdateMerchantCommodities>();
	autoReg.autoRegister<C2SPacketType::SyncCustomTipResult>();
	autoReg.autoRegister<C2SPacketType::RelaseItemSkill>();
	autoReg.autoRegister<C2SPacketType::BuildWarOpenShop>();
	autoReg.autoRegister<C2SPacketType::BuildWarGrade>();
	autoReg.autoRegister<C2SPacketType::BuildWarOpenGuessResult>();
	autoReg.autoRegister<C2SPacketType::BuildWarGuessVisit>();
	autoReg.autoRegister<C2SPacketType::BuildWarGuessSuc>();
	autoReg.autoRegister<C2SPacketType::BuildWarShowResult>();
	autoReg.autoRegister<C2SPacketType::GetCommodity>();
	autoReg.autoRegister<C2SPacketType::UnlockCommodity>();
	autoReg.autoRegister<C2SPacketType::PlayerInteractionActionMesage>();
	autoReg.autoRegister<C2SPacketType::AttackEntity>();
	autoReg.autoRegister<C2SPacketType::ConsumeTipResult>();
	autoReg.autoRegister<C2SPacketType::BuyEnchantmentProp>();
	autoReg.autoRegister<C2SPacketType::BuySuperProp>();
	autoReg.autoRegister<C2SPacketType::BuyCustomProp>();
	autoReg.autoRegister<C2SPacketType::ClickBackHall>();
	autoReg.autoRegister<C2SPacketType::LongHitEntity>();
	autoReg.autoRegister<C2SPacketType::UseFishingRod>();
	autoReg.autoRegister<C2SPacketType::UseCannon>();
	autoReg.autoRegister<C2SPacketType::UpdateUserMoney>();
	autoReg.autoRegister<C2SPacketType::BuyBullet>();
	autoReg.autoRegister<C2SPacketType::RanchBuyItem>();
	autoReg.autoRegister<C2SPacketType::RanchBuyBuildItem>();
	autoReg.autoRegister<C2SPacketType::RanchOperation>();
	autoReg.autoRegister<C2SPacketType::RanchReceive>();
	autoReg.autoRegister<C2SPacketType::RanchExpand>();
	autoReg.autoRegister<C2SPacketType::RanchShortcut>();
	autoReg.autoRegister<C2SPacketType::RanchDestroyHouse>();
	autoReg.autoRegister<C2SPacketType::RanchSellItem>();
	autoReg.autoRegister<C2SPacketType::RanchBuyItems>();
	autoReg.autoRegister<C2SPacketType::RanchBuildTakeProduct>();
	autoReg.autoRegister<C2SPacketType::RanchBuildQueueOperation>();
	autoReg.autoRegister<C2SPacketType::RanchBuildRemove>();
	autoReg.autoRegister<C2SPacketType::RanchOrderOperate>();
	autoReg.autoRegister<C2SPacketType::RanchExBegin>();
	autoReg.autoRegister<C2SPacketType::RanchExTaskFinish>();
	autoReg.autoRegister<C2SPacketType::RanchGiftsOrInvite>();
	autoReg.autoRegister<C2SPacketType::RanchHelpFinish>();
	autoReg.autoRegister<C2SPacketType::ReceiveMailReward>();
	autoReg.autoRegister<C2SPacketType::ReceiveRanchAchievementReward>();
	autoReg.autoRegister<C2SPacketType::RanchGoExplore>();
	autoReg.autoRegister<C2SPacketType::ChangeCurrentItemInfo>();
	autoReg.autoRegister<C2SPacketType::SpeedUpCrop>();
	autoReg.autoRegister<C2SPacketType::UseCubeFinshOrder>();
	autoReg.autoRegister<C2SPacketType::BuyFlyingPermissionResult>();
	autoReg.autoRegister<C2SPacketType::ResetCloseup>();
	autoReg.autoRegister<C2SPacketType::KeepItem>();
	autoReg.autoRegister<C2SPacketType::OpenEnchantMent>();
	autoReg.autoRegister<C2SPacketType::EnchantmentEffectClick>();
	autoReg.autoRegister<C2SPacketType::EnchantmentQuick>();
	autoReg.autoRegister<C2SPacketType::SelectLottery>();
	autoReg.autoRegister<C2SPacketType::LotteryAgain>();
	autoReg.autoRegister<C2SPacketType::HallLotteryAgain>();
	autoReg.autoRegister<C2SPacketType::SetSpYaw>();
	autoReg.autoRegister<C2SPacketType::EffectGunFire>();
	autoReg.autoRegister<C2SPacketType::EffectGunFireResult>();
	autoReg.autoRegister<C2SPacketType::EffectGunFireExplosionResult>();
	autoReg.autoRegister<C2SPacketType::StopLaserGun>();
	autoReg.autoRegister<C2SPacketType::ConsumeBullet>();
	autoReg.autoRegister<C2SPacketType::BirdBagOperation>();
	autoReg.autoRegister<C2SPacketType::BirdStoreOperation>();
	autoReg.autoRegister<C2SPacketType::BirdPersonalStoreBuyGoods>();
	autoReg.autoRegister<C2SPacketType::BirdFuse>();
	autoReg.autoRegister<C2SPacketType::BirdOpenTreasureChest>();
	autoReg.autoRegister<C2SPacketType::BirdLottery>();
	autoReg.autoRegister<C2SPacketType::BirdTask>();
	autoReg.autoRegister<C2SPacketType::BirdFeed>();
	autoReg.autoRegister<C2SPacketType::BirdSetDress>();
	autoReg.autoRegister<C2SPacketType::GlideOperation>();
	autoReg.autoRegister<C2SPacketType::BirdOpenEggChest>();
	autoReg.autoRegister<C2SPacketType::BirdCheckin>();
	autoReg.autoRegister<C2SPacketType::PlayingSelectableAction>();
	autoReg.autoRegister<C2SPacketType::UpdateUserSelectableAction>();
	autoReg.autoRegister<C2SPacketType::SendGuideInfo>();
	autoReg.autoRegister<C2SPacketType::WatchAdFinished>();
	autoReg.autoRegister<C2SPacketType::PlaceSchematic>();
	autoReg.autoRegister<C2SPacketType::FormulationSubmit>();
	autoReg.autoRegister<C2SPacketType::RemoveItemPosition>();
	autoReg.autoRegister<C2SPacketType::RechgargeResult>();
	autoReg.autoRegister<C2SPacketType::ClientCommonData>();
	autoReg.autoRegister<C2SPacketType::VehicleHornSoundSource>();
	autoReg.autoRegister<C2SPacketType::SkyBlockOpenGame>();
	autoReg.autoRegister<C2SPacketType::BindEntity>();
	autoReg.autoRegister<C2SPacketType::UnbindEntity>();
	autoReg.autoRegister<C2SPacketType::FlyingMountMovement>();
	autoReg.autoRegister<C2SPacketType::FloatingMountMovement>();
	autoReg.autoRegister<C2SPacketType::PlayerSprintChanged>();

	// The 2023 client sends its PlayerMovement on pid 8 (the 2020 logic used pid
	// 8 for VehicleMovement). The payload is the 2020 PlayerMovement layout:
	//   i32 runtimeId, real32 x/y/z/yaw/pitch, bool onGround/moving/rotating
	// as seen in server_console.log, so pid 8 must be decoded as
	// C2SPacketPlayerMovement. This must stay AFTER the autoRegister calls:
	// autoRegister<X>() recursively registers every id up to X, so registering
	// it earlier is silently overwritten by the next autoRegister.
	C2SDataPacketFactory::getInstance()->registerCreator<C2SPacketPlayerMovement>(8);

	// End before ProtocolEnd - we skip some packets
	// ProtocolEnd is not registered to avoid registering everything

	// Receive callback: RaknetInstance invokes this on its own network
	// thread once per decoded C2S packet. The sender (rakssid) is already
	// set on the packet by handleNormalData, so we can reply directly.
	m_impl->raknet->recv([this](std::shared_ptr<DataPacket> packet) {
        try
		{
			if (!packet || !m_impl)
				return;
			const std::uint16_t pid = static_cast<std::uint16_t>(packet->pid());
			const std::uint64_t rakssid = packet->getSender();

			// One line per packet id on first sight, so a client that sends an
			// unexpected id can be diagnosed from server_console.log.
			if (m_impl->pidCounts[pid]++ == 0)
				std::cout << "GameNetwork: first C2S pid=" << pid
					<< " from session=" << rakssid << std::endl;

			// Copy the handler while locked, then invoke it without holding the
			// registry mutex. Handlers may register or replace other handlers.
			PacketHandler handler;
			{
				std::lock_guard<std::mutex> lock(m_impl->handlersMutex);
				auto it = m_impl->handlers.find(pid);
				if (it != m_impl->handlers.end())
					handler = it->second;
			}
			if (handler)
			{
				handler(packet, rakssid);
				return;
			}

			if (pid == static_cast<std::uint16_t>(C2SPacketType::Login))
				handleLogin(packet, rakssid);
			else if (pid == static_cast<std::uint16_t>(C2SPacketType::ChatMessageString))
				handleChat(packet, rakssid);
			else if (pid == static_cast<std::uint16_t>(C2SPacketType::PlayerMovement) || pid == 8)
				handlePlayerMovement(packet, rakssid);
			else if (pid == static_cast<std::uint16_t>(C2SPacketType::SendPlayerRotation))
				handlePlayerRotation(packet, rakssid);
			else if (pid == static_cast<std::uint16_t>(C2SPacketType::MovementInput))
				handlePlayerMovementInput(packet, rakssid);
		}
		catch (const std::exception& e)
		{
			std::cerr << "GameNetwork: packet handler failed: " << e.what() << "\n";
		}
		catch (...)
		{
			std::cerr << "GameNetwork: packet handler failed with an unknown exception\n";
		}
	});



	// Let /pangu commands send real S2C packets (teleport, debug feedback).
	GameCmdMgr::setPacketSender([this](std::shared_ptr<DataPacket> packet, std::uint64_t rakssid) {
		send(std::move(packet), rakssid);
	});

	m_impl->raknet->listen(maxSessions);
	m_listening = true;

	std::cout << "GameNetwork: listening on RakNet port " << port << "\n";
	return true;
}

void GameNetwork::close()
{
	m_listening = false;
	if (m_impl && m_impl->raknet)
	{
		m_impl->raknet->tearDown();
		m_impl->raknet.reset();
	}
	m_impl.reset();
}

void GameNetwork::send(std::shared_ptr<DataPacket> packet, std::uint64_t rakssid)
{
	if (!m_listening || !m_impl || !m_impl->raknet)
		return;
	m_impl->raknet->send(packet, rakssid);
}

void GameNetwork::registerHandler(std::uint16_t pid, PacketHandler handler)
{
	if (!m_impl)
		return;
	std::lock_guard<std::mutex> lock(m_impl->handlersMutex);
	m_impl->handlers[pid] = std::move(handler);
}

void GameNetwork::handleChat(std::shared_ptr<DataPacket> packet, std::uint64_t rakssid)
{
	auto chat = std::dynamic_pointer_cast<C2SPacketChatString>(packet);
	if (!chat || !m_impl)
		return;

	// Extract the chat message from the ChatComponentString.
	auto* cs = dynamic_cast<ChatComponentString*>(chat->m_chatComponent.get());
	if (!cs)
		return;

	std::string msg = cs->msg.c_str();
	if (msg.empty())
	{
		std::cout << "[chat] empty message ignored for session " << rakssid << std::endl;
		return;
	}
	if (msg.size() > 100)
	{
		std::cerr << "[chat] message longer than 100 chars dropped for session " << rakssid << std::endl;
		return;
	}

	// The speaker name is NOT taken from the packet. The 2020 reference chat
	// handler (C2SPlayerActionPacketHandles) builds the outgoing component with
	// clientPeer->getName(), i.e. the name supplied at login. Clients leave
	// payerNickName empty in C2S chat, so echoing it back produced the empty
	// "<>:" speaker the user sees. Fall back to the packet name only when we
	// never saw a login for this session.
	std::string playerName;
	int speakerEntityId = 1;
	auto nameIt = m_impl->players.find(rakssid);
	if (nameIt != m_impl->players.end())
	{
		playerName = nameIt->second.name;
		speakerEntityId = nameIt->second.entityId;
	}
	if (playerName.empty())
		playerName = cs->payerNickName.c_str();
	if (playerName.empty())
		playerName = "Player";

	// Recorded in server.log as well, so a session can be checked afterwards.
	LordLogInfo("[chat] %s: %s", playerName.c_str(), msg.c_str());

	// Route to GameCmdMgr for /pangu command handling. Commands are never
	// echoed back as chat text.
	auto stateIt = m_impl->players.find(rakssid);
	const int entityState = (stateIt != m_impl->players.end()) ? stateIt->second.entityState : 7;
	if (GameCmdMgr::consumeCmd(rakssid, playerName, msg, entityState, speakerEntityId))
		return;

	std::cout << "[chat] " << playerName << ": " << msg << std::endl;

	// S2C ChatMessageString (pid 41). m_chatType = 1 selects
	// ChatComponentString (0 is a translation component) - same value the
	// reference ServerPacketSender::sendChat() uses. The component carries the
	// login name so the client renders "<Name>: message" instead of "<>:".
	// The speaker id must be an entity the client actually knows, otherwise its
	// player lookup fails and it falls back to the (empty) payerNickName.
	auto chatComp = std::make_shared<ChatComponentString>(
		speakerEntityId, LORD::String(msg.c_str()), LORD::String(playerName.c_str()));

	// Broadcast to every known session, including the sender - the reference
	// loops over all players in the tracker group and sends to each rakssid.
	for (const auto& kv : m_impl->players)
	{
		auto s2cChat = std::make_shared<S2CPacketChatString>(BLOCKMAN::void_value);
		s2cChat->m_chatType = 1;
		s2cChat->m_chatComponent = chatComp;
		send(s2cChat, kv.first);
	}
}

// Build the 2023 client's pid 194 (S2CPacketEntityPlayerTeleportWithMotion)
// exactly as the client's deserializer and handler expect.
//
// The decompiled client handler (S2CEntityPacketHandles_C45AA0) reads the
// deserialized packet object fields, not a raw byte frame at fixed offsets:
//   *(a1 + 20) -> entity id
//   *(a1 + 24) -> first value  (used in the v7 array fed to func_F36920)
//   *(a1 + 28) -> second value (v7[1])
//   *(a1 + 32) -> third value  (v7[2])
// It then:
//   - looks up the entity by entity id via DataCache_70DB00,
//   - runs func_F36920(&v9, entityId, v7) to compute v9/v10/v11 (yaw + positions),
//   - writes v9/v10/v11 * 32.0 as fixed-point into the entity's motion slots,
//   - only applies setPositionAndRotation if DisableMovement is false.
//
// The registered packet layout is:
//   i32 m_entityId, float m_x, m_y, m_z, m_mx, m_my, m_mz, bool m_isOnGround
// so we send the real entity id in m_entityId and the world position in
// m_x/m_y/m_z, plus a small nonzero motion so F36920 behaves like a real
// walking update instead of teleporting the other client into the air.
std::shared_ptr<DataPacket> makeEntityPlayerTeleportWithMotionPacket(
	int entityId, int posX32, int posY32, int posZ32, float yaw)
{
	// Send world floats, because the client's packet stores world floats.
	const float x = static_cast<float>(posX32) / 32.0f;
	const float y = static_cast<float>(posY32) / 32.0f;
	const float z = static_cast<float>(posZ32) / 32.0f;

	// Small motion in the player's facing direction so the handler's F36920
	// path is a moving update rather than a static teleport that leaves the
	// other client floating and then dropping.
	const float cosY = std::cos(yaw);
	const float sinY = std::sin(yaw);
	const float motionStep = 0.125f; // small, visible step, not a teleport burst

	auto packet = std::make_shared<S2CPacketEntityPlayerTeleportWithMotion>(BLOCKMAN::void_value);
	packet->m_entityId = entityId;
	packet->m_x = x;
	packet->m_y = y;
	packet->m_z = z;
	packet->m_mx = sinY * motionStep;
	packet->m_my = 0.0f;
	packet->m_mz = cosY * motionStep;
	packet->m_isOnGround = true;
	return packet;
}

// Relays a C2S player movement packet to every other client. The 2023 client
// only handles S2CPacketEntityPlayerTeleportWithMotion (pid 194) for player
// position updates — its C45AA0 handler reads float x/y/z from the packet and
// computes yaw internally. Sending the 2020-style S2CPacketEntityTeleport
// (pid 22, fixed-point ints) or S2CPacketEntityMovement (pid 21, i16 delta)
// is ignored by the 2023 client, which is why only one player's movement
// synced before this fix. We now send pid 194 for every update (not just
// periodic resync), matching what the 2020 reference server does in
// broadCastPlayerMovementWithMotion.
void GameNetwork::syncPlayersToSession(std::uint64_t rakssid)
{
	if (!m_impl)
		return;
	auto target = m_impl->players.find(rakssid);
	if (target == m_impl->players.end())
		return;
	const auto& self = target->second;
	const int curPlayers = static_cast<int>(m_impl->players.size());

	// Every other player, at its current position, to this session.
	for (const auto& kv : m_impl->players)
	{
		if (kv.first == rakssid)
			continue;
		const auto& other = kv.second;
		send(makeSpawnPlayerPacket(other.name, other.platformUserId, other.entityId,
			other.posX32, other.posY32, other.posZ32, other.yaw, other.pitch), rakssid);
		send(makeUserAttrPacket(other.entityId), rakssid);
		send(makeUserInPacket(other.name, other.platformUserId, curPlayers, m_impl->maxPlayers), rakssid);
	}

	// This player, at the position the server currently knows, to everyone else.
	for (const auto& kv : m_impl->players)
	{
		if (kv.first == rakssid)
			continue;
		send(makeSpawnPlayerPacket(self.name, self.platformUserId, self.entityId,
			self.posX32, self.posY32, self.posZ32, self.yaw, self.pitch), kv.first);
		send(makeUserAttrPacket(self.entityId), kv.first);
		send(makeUserInPacket(self.name, self.platformUserId, curPlayers, m_impl->maxPlayers), kv.first);
	}

	send(makeUserInPacket(self.name, self.platformUserId, curPlayers, m_impl->maxPlayers), rakssid);
}

void GameNetwork::handlePlayerMovement(std::shared_ptr<DataPacket> packet, std::uint64_t rakssid)
{
	auto move = std::dynamic_pointer_cast<C2SPacketPlayerMovement>(packet);
	if (!move || !m_impl)
		return;

	auto it = m_impl->players.find(rakssid);
	if (it == m_impl->players.end())
		return;
	auto& self = it->second;

	if (!std::isfinite(move->m_x) || !std::isfinite(move->m_y) || !std::isfinite(move->m_z)
		|| !std::isfinite(move->m_yaw) || !std::isfinite(move->m_pitch))
		return;
	if (move->m_moving && (move->m_y < -500.0f || move->m_y > 500.0f))
		return;

	self.posX32 = static_cast<int>(std::floor(move->m_x * 32.0f));
	self.posY32 = static_cast<int>(std::floor(move->m_y * 32.0f));
	self.posZ32 = static_cast<int>(std::floor(move->m_z * 32.0f));
	self.yaw = move->m_yaw;
	self.pitch = move->m_pitch;

	// A movement packet means this client is loaded and in the world. The login
	// burst (SpawnPlayer/UserAttr for the players already online) is sent before
	// the 2023 client finishes loading, so it drops it - that is why a later
	// joiner saw nobody. Re-sync now that the world is up, with real positions.
	++self.movementUpdates;
	if (!self.spawnsSynced)
	{
		self.spawnsSynced = true;
		std::cout << "GameNetwork: player " << self.name << " is in world (first movement), re-syncing "
			<< (m_impl->players.size() > 1 ? m_impl->players.size() - 1 : 0)
			<< " other player(s)" << std::endl;
		syncPlayersToSession(rakssid);
	}


	// Only relay if position actually changed (movement), matching what the 2023
	// client's C45AA0 handler needs: it reads float x/y/z and computes yaw
	// internally via getNextYaw. Sending when nothing moved wastes bandwidth and
	// causes the 1-second sync delay the user sees.
	//
	// The 2020 reference server also sends S2CPacketAnimate (pid 30) for every movement
	// update so the other clients play the walk animation; without it the other player
	// stands still even though their position updates. Animate drives the animation state
	// machine, while pid 194 drives the position, so both are needed.
	const bool moved = (self.posX32 != self.lastX32) || (self.posY32 != self.lastY32) || (self.posZ32 != self.lastZ32);
	if (moved)
	{
		for (const auto& kv : m_impl->players)
		{
			if (kv.first == rakssid)
				continue;
				// Position update (pid 194): the 2023 client's C45AA0 handler reads the
				// deserialized packet fields (entity id + three floats) and runs func_F36920
				// to update position + motion. Send world floats so the handler's position
				// path fires correctly.
				send(makeEntityPlayerTeleportWithMotionPacket(self.entityId,
					self.posX32, self.posY32, self.posZ32, self.yaw), kv.first);
				// Animation driver (pid 30, S2CPacketAnimate): the other client uses this to
				// pick the walk animation instead of idling while the position updates.
				// PacketAnimateType::ANIMATE_TYPE_BASE_ACTION is the base-action slot the
				// 2023 client's animate handler feeds to the model's animation state machine;
				// value 0 + holdItemId 0 is the standard walk animate broadcast by the 2020
				// server for a moving player.
				auto anim = std::make_shared<S2CPacketAnimate>();
				anim->m_entityRuntimeId = self.entityId;
				anim->m_animateType = NETWORK_DEFINE::PacketAnimateType::ANIMATE_TYPE_BASE_ACTION;
				anim->m_value = 0;
				anim->m_holdItemId = 0;
				send(anim, kv.first);
		}
		self.lastX32 = self.posX32;
		self.lastY32 = self.posY32;
		self.lastZ32 = self.posZ32;
	}

	if (!self.loggedMovement)
	{
		self.loggedMovement = true;
		std::cout << "GameNetwork: relaying movement for " << self.name
			<< " entityId=" << self.entityId
			<< " pos=(" << move->m_x << ", " << move->m_y << ", " << move->m_z << ")"
			<< " to " << (m_impl->players.size() > 0 ? m_impl->players.size() - 1 : 0)
			<< " session(s)" << std::endl;
	}
	// Periodic relay trace (every 40 updates) so a session test can be followed
	// in server_console.log without flooding it.
	else if (++self.relayedCount % 40 == 0)
	{
		std::cout << "GameNetwork: relay " << self.relayedCount << " for " << self.name
			<< " entityId=" << self.entityId
			<< " pos32=(" << self.posX32 << ", " << self.posY32 << ", " << self.posZ32 << ")"
			<< " to " << (m_impl->players.size() > 0 ? m_impl->players.size() - 1 : 0)
			<< " session(s)" << std::endl;
	}
}

	// C2S SendPlayerRotation: rotation only, no position change.
	// The 2023 client applies rotation to other players via S2CPacketSyncPlayerRotation
	// (pid 3): SyncPlayerRotation with rotationYaw/rotationPitch as FixedLengthInteger<uint8_t>.
	// Without this relay the other clients never see the player's head turn - they keep
	// showing the back because their cached yaw never updates. The C45AA0 pid-194 handler
	// computes yaw via getNextYaw from position only, so a pid 194 alone won't carry a pure
	// rotation change; the SyncPlayerRotation packet is the one that actually rotates the
	// rendered model for other clients.
void GameNetwork::handlePlayerRotation(std::shared_ptr<DataPacket> packet, std::uint64_t rakssid)
{
	auto rotation = std::dynamic_pointer_cast<C2SPacketSendPlayerRotation>(packet);
	if (!rotation || !m_impl)
		return;

	auto it = m_impl->players.find(rakssid);
	if (it == m_impl->players.end())
		return;
	auto& self = it->second;

	if (!std::isfinite(rotation->yaw) || !std::isfinite(rotation->pitch))
		return;

	self.yaw = rotation->yaw;
	self.pitch = rotation->pitch;

	// The 2023 client rotates other players' heads through S2CPacketSyncPlayerRotation
	// (pid 3): playerEntityId + rotationYaw/rotationPitch as FixedLengthInteger<uint8_t>.
	// That is the packet the head-rotation C2S you posted produces on the wire. Relay it
	// to every other client so their model turns with the player instead of staying locked
	// on the back.
	for (const auto& kv : m_impl->players)
	{
		if (kv.first == rakssid)
			continue;
		auto rot = std::make_shared<S2CPacketSyncPlayerRotation>();
		rot->playerEntityId = self.entityId;
		// FixedLengthInteger<uint8_t> = float * 256, truncated to u8.
		rot->rotationYaw = static_cast<std::uint8_t>(std::floor(rotation->yaw * 256.0f));
		rot->rotationPitch = static_cast<std::uint8_t>(std::floor(rotation->pitch * 256.0f));
		send(rot, kv.first);
	}
}

// C2S MovementInput: the forward/strafe axis the client drives the entity with;
// the other clients need it for the walk animation and prediction.
void GameNetwork::handlePlayerMovementInput(std::shared_ptr<DataPacket> packet, std::uint64_t rakssid)
{
	auto input = std::dynamic_pointer_cast<C2SPacketMovementInput>(packet);
	if (!input || !m_impl)
		return;

	auto it = m_impl->players.find(rakssid);
	if (it == m_impl->players.end())
		return;
	const auto& self = it->second;

	for (const auto& kv : m_impl->players)
	{
		if (kv.first == rakssid)
			continue;
		auto sync = std::make_shared<S2CPacketSyncPlayerMovementInput>();
		sync->playerEntityId = self.entityId;
		sync->forward = input->forward;
		sync->strafe = input->strafe;
		send(sync, kv.first);
	}
}

void GameNetwork::handleLogin(std::shared_ptr<DataPacket> packet, std::uint64_t rakssid)
{
	auto login = std::dynamic_pointer_cast<C2SPacketLogin>(packet);
	if (!login)
	{
		std::cerr << "GameNetwork: failed to cast login packet\n";
		return;
	}

	std::cout << "GameNetwork: login "
		<< login->m_playerName.c_str()
		<< " engineVersion=" << login->m_engineVersion
		<< " platformUserId=" << login->m_platformUserId
		<< " session=" << rakssid << "\n";

	// 1. Engine version check (matches 2020 C2SInitPacketHandles::handlePacket).
	const int curVersion = BLOCKMAN::ScriptSetting::m_engineVersion;
	if (login->m_engineVersion != curVersion)
	{
		auto result = std::make_shared<S2CPacketCheckCSVersionResult>();
		result->m_success = false;
		result->m_serverVersion = curVersion;
		send(result, rakssid);
		std::cout << "GameNetwork: version mismatch, client="
			<< login->m_engineVersion << " server=" << curVersion << "\n";
		return;
	}

	// Remember the login: the name is the authoritative speaker name for chat
	// (exactly like ClientPeer::getName() in the 2020 reference server), and the
	// entity id is the one every packet about this player refers to.
	const std::string playerName = login->m_playerName.c_str();
	const std::uint64_t platformUserId = login->m_platformUserId;
	auto& self = m_impl->players[rakssid];
	self.name = playerName;
	self.platformUserId = platformUserId;
	if (self.entityId == 0)
		self.entityId = m_impl->nextEntityId++;
	// 7 = spawned/alive, which is what the pangu command permission checks
	// (disableFly, setModel, heal, killself) expect for a live player.
	self.entityState = 7;
	const int entityId = self.entityId;

	// 2. Accept the login.
	auto loginResult = std::make_shared<S2CPacketLoginResult>();
	loginResult->m_resultCode = static_cast<std::int32_t>(NETWORK_DEFINE::PacketLoginResult::emSucc);
	send(loginResult, rakssid);
	std::cout << "GameNetwork: login accepted session=" << rakssid << "\n";

	// 3. Send player loading data sequence for 2023 client compatibility.
	// The 2023 client expects these packets after successful login to initialize
	// player data. Without them, the client shows "player data loading error".

	// 3a. Send GameInfo packet (pid 15) - contains spawn position, recipes, game type, etc.
	auto gameInfo = std::make_shared<S2CPacketGameInfo>();
	gameInfo->m_playerRuntimeId = entityId; // this session's server side entity id
	gameInfo->spawnPos = {0, 64, 0}; // Default spawn position
	gameInfo->recipes.clear();
	gameInfo->isTimeStopped = false;
	gameInfo->sex = 1; // Default sex (1=boy, 2=girl)
	gameInfo->vip = 0;
	gameInfo->m_gameType = "survival";
	gameInfo->m_defaultIdle = 0;
	gameInfo->m_selectableActions.clear();
	gameInfo->m_coinMapping.clear();
	send(gameInfo, rakssid);
	std::cout << "GameNetwork: sent GameInfo to session=" << rakssid << "\n";

	// 3b. Send DBDataReady packet (pid 348) - signals database data is ready
	auto dbDataReady = std::make_shared<S2CPacketDBDataReady>();
	send(dbDataReady, rakssid);
	std::cout << "GameNetwork: sent DBDataReady to session=" << rakssid << "\n";

	// 3c. Send UserAttr packet (pid 68) - player appearance data
	send(makeUserAttrPacket(entityId), rakssid);
	std::cout << "GameNetwork: sent UserAttr to session=" << rakssid << "\n";

	// 3d. The client builds its own player entity from GameInfo (its runtime id
	// above) and UserAttr, so no SpawnPlayer is sent for it - the 2020 server
	// only spawns other players. Sending one for the local entity made the
	// client spawn a duplicate "other" player that never moved.
	std::cout << "GameNetwork: local entity id=" << entityId
		<< " for " << playerName << " session=" << rakssid << std::endl;

	// 3e. Send InitMoney packet (pid 83) - initial currency
	auto initMoney = std::make_shared<S2CPacketInitMoney>();
	initMoney->diamondBlues = i64(0);
	initMoney->diamondGolds = i64(0);
	initMoney->golds = i64(0);
	send(initMoney, rakssid);
	std::cout << "GameNetwork: sent InitMoney to session=" << rakssid << "\n";

	// 3f. Tell the client about the other players, and tell the others about
	// this one. S2CPacketUserIn is what fills the client's Users list
	// (Settings > Players): UserManager::addUser only runs from its handler.
	// SpawnPlayer + UserAttr make the other players visible in the world.
	syncPlayersToSession(rakssid);
	// Every client now knows every player at its current position, so the next
	// movement update can be sent as a delta for all of them.
	for (auto& kv : m_impl->players)
	{
		kv.second.lastX32 = kv.second.posX32;
		kv.second.lastY32 = kv.second.posY32;
		kv.second.lastZ32 = kv.second.posZ32;
	}
	std::cout << "GameNetwork: sent UserIn for " << playerName
		<< " (platformUserId=" << platformUserId << ") to " << m_impl->players.size()
		<< " session(s)" << std::endl;
}

}

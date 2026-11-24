#include "stdafx.h"
#include "../Minecraft.World/MoveVehiclePacket.h"
#include "PlayerConnection.h"
#include "ServerPlayer.h"
#include "ServerLevel.h"
#include "ServerPlayerGameMode.h"
#include "PlayerList.h"
#include "MinecraftServer.h"
#include "../Minecraft.World/net.minecraft.commands.h"
#include "../Minecraft.World/net.minecraft.network.h"
#include "../Minecraft.World/net.minecraft.world.entity.item.h"
#include "../Minecraft.World/net.minecraft.world.level.h"
#include "../Minecraft.World/net.minecraft.world.level.dimension.h"
#include "../Minecraft.World/net.minecraft.world.item.h"
#include "../Minecraft.World/net.minecraft.world.item.trading.h"
#include "../Minecraft.World/net.minecraft.world.damagesource.h"
#include "../Minecraft.World/net.minecraft.world.effect.h"
#include "../Minecraft.World/net.minecraft.world.inventory.h"
#include "../Minecraft.World/net.minecraft.world.level.tile.entity.h"
#include "../Minecraft.World/net.minecraft.world.level.saveddata.h"
#include "../Minecraft.World/net.minecraft.world.entity.animal.h"
#include "../Minecraft.World/net.minecraft.network.h"
#include "../Minecraft.World/net.minecraft.world.food.h"
#include "../net.minecraft.world.entity.h"
#include "../net.minecraft.world.entity.npc.h"
#include "../Minecraft.World/AABB.h"
#include "../Minecraft.World/Pos.h"
#include "../Minecraft.World/SharedConstants.h"
#include "../Minecraft.World/ChatPacket.h"
#include "../Minecraft.World/StringHelpers.h"
#include "../Minecraft.World/Socket.h"
#include "../Minecraft.World/Achievements.h"
#include "../Minecraft.World/net.minecraft.h"
#include "../Minecraft.World/LevelData.h"
#include "../Minecraft.World/Pos.h"
#include "../Minecraft.World/Achievements.h"
#include "../Minecraft.World/Player.h"
#include "EntityTracker.h"
#include "ServerConnection.h"
#include "../Minecraft.World/GenericStats.h"
#include "../Minecraft.World/JavaMath.h"
#include "../Minecraft.World/Enchantment.h"

#include "../Minecraft.World/ListTag.h"
// 4J Added
#include "../Minecraft.World/net.minecraft.world.item.crafting.h"
#include "../Minecraft.World/CraftingContainer.h"
#include "../Minecraft.World/FireworksRecipe.h"
#include "../Minecraft.World/BannerPatternRecipe.h"
#include "../Minecraft.World/CraftItemPacket.h"
#include "Options.h"

//neo: Command Includes
#include "TeleportCommand.h"
#include "../Minecraft.World/GiveItemCommand.h"
#include "../Minecraft.World/TimeCommand.h"
#include "../Minecraft.World/KillCommand.h"
#include "../Minecraft.World/GameModeCommand.h"
#include "../Minecraft.World/ToggleDownfallCommand.h"

#include <sstream>

#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
#include "../Minecraft.Server/ServerLogManager.h"
#include "../Minecraft.Server/Access/Access.h"
#include "../Minecraft.Server/FourKitBridge.h"
extern bool g_Win64DedicatedServer;
#endif

//neo: added
#include "ItemNameMap.h"
#include "../Minecraft.World/ByteArrayOutputStream.h"

namespace
{
	// Anti-cheat thresholds. Keep server-side checks authoritative even in host mode.
	// Base max squared displacement allowed per move packet before speed flags trigger.
	const double kMoveBaseAllowanceSq = 100.0;
	// Extra squared displacement allowance derived from current server-side velocity.
	const double kMoveVelocityAllowanceScale = 100.0;
	// Max squared distance for interact/attack when the target is visible (normal reach).
	const double kInteractReachSq = 6.0 * 6.0;
	// Stricter max squared distance used when LOS is blocked to reduce wall-hit abuse.
	const double kInteractBlockedReachSq = 3.0 * 3.0;
}

Random PlayerConnection::random;


PlayerConnection::PlayerConnection(MinecraftServer *server, Connection *connection, shared_ptr<ServerPlayer> player)
{
	// 4J - added initialisers
	done = false;
	tickCount = 0;
	aboveGroundTickCount = 0;
	elytraDurabilityTicks = 0;
	xLastOk = yLastOk = zLastOk = 0;
	synched = true;
	hasDoneFirstTickFourKit = false;
	didTick = false;
	lastKeepAliveId = 0;
	lastKeepAliveTime = 0;
	lastKeepAliveTick = 0;
	chatSpamTickCount = 0;
	dropSpamTickCount = 0;

	this->server = server;
	this->connection = connection;
	connection->setListener(this);
	this->player = player;
	//	player->connection = this;		// 4J - moved out as we can't assign in a ctor
	InitializeCriticalSection(&done_cs);

	m_bCloseOnTick = false;
	m_bWasKicked = false;

	m_friendsOnlyUGC = false;
	m_offlineXUID = INVALID_XUID;
	m_onlineXUID = INVALID_XUID;
	m_bHasClientTickedOnce = false;
	m_logSmallId = 0;

	// Cache the first valid transport smallId because disconnect teardown can clear it before the server logger runs.
	if (this->connection != NULL && this->connection->getSocket() != NULL)
	{
		m_logSmallId = this->connection->getSocket()->getSmallId();
	}

	setShowOnMaps(app.GetGameHostOption(eGameHostOption_Gamertags)!=0?true:false);
}

PlayerConnection::~PlayerConnection()
{
	delete connection;
	DeleteCriticalSection(&done_cs);
}

unsigned char PlayerConnection::getLogSmallId()
{
	// Fall back to the live socket only while the cached value is still empty.
	if (m_logSmallId == 0 && connection != NULL && connection->getSocket() != NULL)
	{
		m_logSmallId = connection->getSocket()->getSmallId();
	}

	return m_logSmallId;
}

void PlayerConnection::tick()
{
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
    if (!hasDoneFirstTickFourKit)
    {
		FourKitBridge::FirePlayerJoin(player->entityId, player->name, player->getUUID(), (unsigned long long)player->getOnlineXuid(), (unsigned long long)player->getXuid());
        hasDoneFirstTickFourKit = true;
    }
#endif

	if( done ) return;

	if( m_bCloseOnTick )
	{
		disconnect( DisconnectPacket::eDisconnect_Closed );
		return;
	}

	didTick = false;
	tickCount++;
	connection->tick();
	if(done) return;

	if ((tickCount - lastKeepAliveTick) > 20 * 1)
	{
		lastKeepAliveTick = tickCount;
		lastKeepAliveTime = System::nanoTime() / 1000000;
		lastKeepAliveId = random.nextInt();
		send(std::make_shared<KeepAlivePacket>(lastKeepAliveId));
	}

	if (chatSpamTickCount > 0)
	{
		chatSpamTickCount--;
	}
	if (dropSpamTickCount > 0)
	{
		dropSpamTickCount--;
	}

	// Ensure server-side player tick runs even when no move packet was received this tick.
	// Without this, environmental damage (drowning, fire, lava) is never applied to clients
	// that don't send frequent move packets.
	if (!didTick && player != nullptr && !server->IsServerPaused() && !app.IsAppPaused())
	{
		player->doTick(false);
	}
}

void PlayerConnection::disconnect(DisconnectPacket::eDisconnectReason reason)
{
	EnterCriticalSection(&done_cs);
	if( done )
	{
		LeaveCriticalSection(&done_cs);
		return;
	}

	std::wstring kickLeaveMessage;
	bool fourKitHandledQuit = false;
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
	if (reason != DisconnectPacket::eDisconnect_Closed &&
		reason != DisconnectPacket::eDisconnect_ConnectionCreationFailed &&
		reason != DisconnectPacket::eDisconnect_Quitting)
	{
		if (FourKitBridge::FirePlayerKick(player->entityId, (int)reason, kickLeaveMessage))
		{
			m_bWasKicked.store(false);
			LeaveCriticalSection(&done_cs);
			return;
		}
	}

	ServerRuntime::ServerLogManager::OnPlayerDisconnected(
		getLogSmallId(),
		(player != NULL) ? player->name : std::wstring(),
		reason,
		true);
	fourKitHandledQuit = FourKitBridge::FirePlayerQuit(player->entityId);
#endif
	app.DebugPrintf("PlayerConnection disconect reason: %d\n", reason );
	player->disconnect();

	// Mark done and release the lock BEFORE the heavy PlayerList work.
	// The actual removal, broadcast, and socket teardown are queued for
	// the next tick, which processes them without holding done_cs.
	done = true;
	LeaveCriticalSection(&done_cs);

	server->getPlayers()->queueDisconnect(player, static_cast<int>(reason),
		kickLeaveMessage, getWasKicked(), fourKitHandledQuit);
}

void PlayerConnection::handlePlayerInput(shared_ptr<PlayerInputPacket> packet)
{
	player->setPlayerInput(packet->getXxa(), packet->getYya(), packet->isJumping(), packet->isSneaking());
}

void PlayerConnection::handleMoveVehicle(shared_ptr<MoveVehiclePacket> packet)
{
	shared_ptr<Entity> vehicle = player->riding;
	if (vehicle == nullptr || !vehicle->instanceof(eTYPE_BOAT) || vehicle->rider.lock() != player) return;

	double dx = packet->x - vehicle->x;
	double dy = packet->y - vehicle->y;
	double dz = packet->z - vehicle->z;
	if (dx * dx + dy * dy + dz * dz - (vehicle->xd * vehicle->xd + vehicle->yd * vehicle->yd + vehicle->zd * vehicle->zd) > 100.0)
	{
		send(std::make_shared<MoveVehiclePacket>(vehicle->x, vehicle->y, vehicle->z, vehicle->yRot, vehicle->xRot));
		return;
	}

	vehicle->absMoveTo(packet->x, packet->y, packet->z, packet->yRot, packet->xRot);
	vehicle->positionRider(player);
}

void PlayerConnection::handleMovePlayer(shared_ptr<MovePlayerPacket> packet)
{
	ServerLevel *level = server->getLevel(player->dimension);

	didTick = true;
	if(synched) m_bHasClientTickedOnce = true;

	if (player->wonGame) return;

	if (!synched)
	{
		double yDiff = packet->y - yLastOk;
		if (packet->x == xLastOk && yDiff * yDiff < 0.01 && packet->z == zLastOk)
		{
			synched = true;
		}
	}

	if (synched)
	{
		if (player->riding != nullptr)
		{

			float yRotT = player->yRot;
			float xRotT = player->xRot;
			player->riding->positionRider(player);
			double xt = player->x;
			double yt = player->y;
			double zt = player->z;

			if (packet->hasRot)
			{
				yRotT = packet->yRot;
				xRotT = packet->xRot;
			}

			player->onGround = packet->onGround;

			player->doTick(false);
			player->ySlideOffset = 0;
			player->absMoveTo(xt, yt, zt, yRotT, xRotT);
			if (player->riding != nullptr) player->riding->positionRider(player);
			server->getPlayers()->move(player);

			// player may have been kicked off the mount during the tick, so
			// only copy valid coordinates if the player still is "synched"
			if (synched) {
				xLastOk = player->x;
				yLastOk = player->y;
				zLastOk = player->z;
			}
			static_cast<Level *>(level)->tick(player);

			return;
		}

		if (player->isSleeping())
		{
			player->doTick(false);
			player->absMoveTo(xLastOk, yLastOk, zLastOk, player->yRot, player->xRot);
			static_cast<Level *>(level)->tick(player);
			return;
		}

		double startY = player->y;
		xLastOk = player->x;
		yLastOk = player->y;
		zLastOk = player->z;


		double xt = player->x;
		double yt = player->y;
		double zt = player->z;

		float yRotT = player->yRot;
		float xRotT = player->xRot;
		const float yRotOld = yRotT;
		const float xRotOld = xRotT;

		if (packet->hasPos && packet->y == -999 && packet->yView == -999)
		{
			packet->hasPos = false;
		}

		if (packet->hasPos)
		{
			xt = packet->x;
			yt = packet->y;
			zt = packet->z;
			double yd = packet->yView - packet->y;
			if (!player->isSleeping() && (yd > 1.65 || yd < 0.1))
			{
				disconnect(DisconnectPacket::eDisconnect_IllegalStance);
				//                logger.warning(player->name + " had an illegal stance: " + yd);
				return;
			}
			if (abs(packet->x) > 32000000 || abs(packet->z) > 32000000)
			{
				disconnect(DisconnectPacket::eDisconnect_IllegalPosition);
				return;
			}
		}
		if (packet->hasRot)
		{
			yRotT = packet->yRot;
			xRotT = packet->xRot;
		}

		// 4J Stu Added to stop server player y pos being different than client when flying
		if(player->abilities.mayfly || player->isAllowedToFly() )
		{
			player->abilities.flying = packet->isFlying;
		}
		else player->abilities.flying = false;

		player->doTick(false);
		player->ySlideOffset = 0;
		player->absMoveTo(xLastOk, yLastOk, zLastOk, yRotT, xRotT);

		if (!synched) return;

		double xDist = xt - player->x;
		double yDist = yt - player->y;
		double zDist = zt - player->z;

		double dist = xDist * xDist + yDist * yDist + zDist * zDist;

		// Anti-cheat: reject movement packets that exceed server-authoritative bounds.
		double velocitySq = player->xd * player->xd + player->yd * player->yd + player->zd * player->zd;
		double maxAllowedSq = kMoveBaseAllowanceSq + (velocitySq * kMoveVelocityAllowanceScale);
		if (player->isAllowedToFly() || player->gameMode->isCreative())
		{
			// Creative / flight-allowed players can move farther legitimately per tick.
			maxAllowedSq *= 1.5;
		}
		if (dist > maxAllowedSq)
		{
			disconnect(DisconnectPacket::eDisconnect_MovedTooQuickly);
			return;
		}

#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
		if (xLastOk != xt || yLastOk != yt || zLastOk != zt || yRotT != yRotOld || xRotT != xRotOld)
		{
			double moveToX, moveToY, moveToZ;
			bool cancelled = FourKitBridge::FirePlayerMove(player->entityId,
				xLastOk, yLastOk, zLastOk,
				xt, yt, zt,
				&moveToX, &moveToY, &moveToZ);
			if (cancelled)
			{
				teleport(xLastOk, yLastOk, zLastOk, yRotT, xRotT);
				return;
			}
			if (moveToX != xt || moveToY != yt || moveToZ != zt)
			{
				xt = moveToX;
				yt = moveToY;
				zt = moveToZ;
				xDist = xt - player->x;
				yDist = yt - player->y;
				zDist = zt - player->z;
			}
		}
#endif

		float r = 1 / 16.0f;
		if (player->bb == nullptr) return;
		bool oldOk = level->getCubes(player, player->bb->copy()->shrink(r, r, r))->empty();

		if (player->onGround && !packet->onGround && yDist > 0)
		{
			// assume the player made a jump
			player->causeFoodExhaustion(FoodConstants::EXHAUSTION_JUMP);
		}

		player->move(xDist, yDist, zDist);

		// 4J Stu - It is possible that we are no longer synched (eg By moving into an End Portal), so we should stop any further movement based on this packet
		// Fix for #87764 - Code: Gameplay: Host cannot move and experiences End World Chunks flickering, while in Splitscreen Mode
		// and Fix for #87788 - Code: Gameplay: Client cannot move and experiences End World Chunks flickering, while in Splitscreen Mode
		if (!synched) return;

		player->onGround = packet->onGround;
		// Since server players don't call travel we check food exhaustion
		// here
		player->checkMovementStatistiscs(xDist, yDist, zDist);

		double oyDist = yDist;

		xDist = xt - player->x;
		yDist = yt - player->y;

		// Clamp tiny Y drift noise to reduce false positives.
		if (yDist > -0.5 && yDist < 0.5)
		{
			yDist = 0;
		}
		zDist = zt - player->z;
		dist = xDist * xDist + yDist * yDist + zDist * zDist;
		bool fail = false;
		if (dist > 0.25 * 0.25 && !player->isSleeping() && !player->gameMode->isCreative() && !player->isAllowedToFly())
		{
			fail = true;
			//            logger.warning(player->name + " moved wrongly!");
			//            System.out.println("Got position " + xt + ", " + yt + ", " + zt);
			//            System.out.println("Expected " + player->x + ", " + player->y + ", " + player->z);
#ifndef _CONTENT_PACKAGE
			wprintf(L"%ls moved wrongly!\n",player->name.c_str());
			app.DebugPrintf("Got position %f, %f, %f\n", xt,yt,zt);
			app.DebugPrintf("Expected %f, %f, %f\n", player->x, player->y, player->z);
#endif
		}
		player->absMoveTo(xt, yt, zt, yRotT, xRotT);

		AABB *playerBB = player->bb;
		if (playerBB == nullptr)
		{
			teleport(xLastOk, yLastOk, zLastOk, yRotT, xRotT);
			return;
		}
		bool newOk = level->getCubes(player, playerBB->copy()->shrink(r, r, r))->empty();
		if (oldOk && (fail || !newOk) && !player->isSleeping() && !player->abilities.spectatorMode)
		{
			teleport(xLastOk, yLastOk, zLastOk, yRotT, xRotT);
			return;
		}
		if (player->abilities.spectatorMode)
		{
			xLastOk = xt;
			yLastOk = yt;
			zLastOk = zt;
		}
		AABB *testBox = playerBB->copy()->grow(r, r, r)->expand(0, -0.55, 0);
		// && server.level.getCubes(player, testBox).size() == 0
		if (!server->isFlightAllowed() && !player->gameMode->isCreative() && !level->containsAnyBlocks(testBox) && !player->isAllowedToFly() && !player->abilities.spectatorMode)
		{
			if (oyDist >= (-0.5f / 16.0f))
			{
				aboveGroundTickCount++;
				if (aboveGroundTickCount > 80)
				{
					//                    logger.warning(player->name + " was kicked for floating too long!");
#ifndef _CONTENT_PACKAGE
					wprintf(L"%ls was kicked for floating too long!\n", player->name.c_str());
#endif
					disconnect(DisconnectPacket::eDisconnect_NoFlying);
					return;
				}
			}
		}
		else
		{
			aboveGroundTickCount = 0;
		}

		player->onGround = packet->onGround;
		server->getPlayers()->move(player);
		if (packet->isFlying)
			player->fallDistance = 0.0f;
		else
			player->doCheckFallDamage(player->y - startY, packet->onGround);

		{
			shared_ptr<ItemInstance> chestItem = player->inventory->armor[LivingEntity::SLOT_CHEST - 1];
			bool elytraFlying = player->isElytraFlying() && !player->onGround
				&& chestItem != nullptr && dynamic_cast<ElytraItem*>(chestItem->getItem()) != nullptr
				&& ElytraItem::isFlyEnabled(chestItem);
			if (elytraFlying)
			{
				if (++elytraDurabilityTicks >= 20)
				{
					elytraDurabilityTicks = 0;
					chestItem->hurtAndBreak(1, dynamic_pointer_cast<LivingEntity>(player));
				}
			}
			else
			{
				elytraDurabilityTicks = 0;
			}
		}
	}
	else if ((tickCount % SharedConstants::TICKS_PER_SECOND) == 0 && !player->abilities.spectatorMode)
	{
		teleport(xLastOk, yLastOk, zLastOk, player->yRot, player->xRot);
	}
}

void PlayerConnection::teleport(double x, double y, double z, float yRot, float xRot, bool sendPacket /*= true*/)
{
	synched = false;
	xLastOk = x;
	yLastOk = y;
	zLastOk = z;
	player->absMoveTo(x, y, z, yRot, xRot);
	// 4J - note that 1.62 is added to the height here as the client connection that receives this will presume it represents y + heightOffset at that end
	// This is different to the way that height is sent back to the server, where it represents the bottom of the player bounding volume
	if(sendPacket) player->connection->send(std::make_shared<MovePlayerPacket::PosRot>(x, y + 1.62f, y, z, yRot, xRot, false, false));
}

void PlayerConnection::handlePlayerAction(shared_ptr<PlayerActionPacket> packet)
{
	ServerLevel *level = server->getLevel(player->dimension);
	player->resetLastActionTime();

	if (packet->action == PlayerActionPacket::DROP_ITEM)
	{
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
		{
			shared_ptr<ItemInstance> selected = player->inventory->getSelected();
			if (selected != nullptr && selected->count > 0)
			{
				int outId = selected->id, outCount = 1, outAux = selected->getAuxValue();
				bool cancelled = FourKitBridge::FirePlayerDropItem(
					player->entityId, selected->id, 1, selected->getAuxValue(),
					&outId, &outCount, &outAux);
				if (cancelled)
					return;
				player->inventory->removeItem(player->inventory->selected, 1);
				shared_ptr<ItemInstance> dropItem = (outId == selected->id)
					? selected->copy()
					: std::make_shared<ItemInstance>(outId, outCount, outAux);
				dropItem->count = outCount;
				if (outAux != selected->getAuxValue()) dropItem->setAuxValue(outAux);
				player->drop(dropItem);
				return;
			}
		}
#endif
		player->drop(false);
		return;
	}
	else if (packet->action == PlayerActionPacket::DROP_ALL_ITEMS)
	{
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
		{
			shared_ptr<ItemInstance> selected = player->inventory->getSelected();
			if (selected != nullptr && selected->count > 0)
			{
				int outId = selected->id, outCount = selected->count, outAux = selected->getAuxValue();
				bool cancelled = FourKitBridge::FirePlayerDropItem(
					player->entityId, selected->id, selected->count, selected->getAuxValue(),
					&outId, &outCount, &outAux);
				if (cancelled)
					return;
				player->inventory->removeItem(player->inventory->selected, selected->count);
				shared_ptr<ItemInstance> dropItem = (outId == selected->id)
					? selected->copy()
					: std::make_shared<ItemInstance>(outId, outCount, outAux);
				dropItem->count = outCount;
				if (outAux != selected->getAuxValue()) dropItem->setAuxValue(outAux);
				player->drop(dropItem);
				return;
			}
		}
#endif
		player->drop(true);
		return;
	}
	else if (packet->action == PlayerActionPacket::RELEASE_USE_ITEM)
	{
		player->releaseUsingItem();
		return;
	}
	else if (packet->action == PlayerActionPacket::ELYTRA_IMPACT)
	{
		float damage = (float)packet->x;
		if (damage > 0.0f)
			player->hurt(DamageSource::fall, damage);
		return;
	}
	else if (packet->action == PlayerActionPacket::ELYTRA_FALL_DAMAGE)
	{
		float damage = (float)packet->x;
		if (damage > 0.0f)
			player->hurt(DamageSource::fall, damage);
		return;
	}

	bool shouldVerifyLocation = false;
	if (packet->action == PlayerActionPacket::START_DESTROY_BLOCK) shouldVerifyLocation = true;
	if (packet->action == PlayerActionPacket::ABORT_DESTROY_BLOCK) shouldVerifyLocation = true;
	if (packet->action == PlayerActionPacket::STOP_DESTROY_BLOCK) shouldVerifyLocation = true;

	int x = packet->x;
	int y = packet->y;
	int z = packet->z;
	if (shouldVerifyLocation)
	{
		double xDist = player->x - (x + 0.5);
		// there is a mismatch between the player's camera and the player's
		// position, so add 1.5 blocks
		double yDist = player->y - (y + 0.5) + 1.5;
		double zDist = player->z - (z + 0.5);
		double dist = xDist * xDist + yDist * yDist + zDist * zDist;
		if (dist > 6 * 6)
		{
			return;
		}
		if (y >= server->getMaxBuildHeight())
		{
			return;
		}
	}

	if (packet->action == PlayerActionPacket::START_DESTROY_BLOCK)
	{
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
		lastLeftClickTick = tickCount;
		{
			shared_ptr<ItemInstance> heldItem = player->inventory->getSelected();
			int iId = heldItem ? heldItem->id : 0;
			int iCount = heldItem ? heldItem->count : 0;
			int iAux = heldItem ? heldItem->getAuxValue() : 0;
			int useItemInHand = 1;
			bool cancelled = FourKitBridge::FirePlayerInteract(
				player->entityId, 1 /* LEFT_CLICK_BLOCK */,
				iId, iCount, iAux,
				x, y, z, packet->face, player->dimension,
				&useItemInHand);
			if (cancelled)
				return;
		}
#endif
		// Anti-cheat: validate spawn protection on the server for mining start.
		if (!server->isUnderSpawnProtection(level, x, y, z, player)) player->gameMode->startDestroyBlock(x, y, z, packet->face);
		else player->connection->send(std::make_shared<TileUpdatePacket>(x, y, z, level));

	}
	else if (packet->action == PlayerActionPacket::STOP_DESTROY_BLOCK)
	{
		player->gameMode->stopDestroyBlock(x, y, z);
		server->getPlayers()->prioritiseTileChanges(x, y, z, level->dimension->id);	// 4J added - make sure that the update packets for this get prioritised over other general world updates
		if (level->getTile(x, y, z) != 0) player->connection->send(std::make_shared<TileUpdatePacket>(x, y, z, level));
	}
	else if (packet->action == PlayerActionPacket::ABORT_DESTROY_BLOCK)
	{
		player->gameMode->abortDestroyBlock(x, y, z);
		if (level->getTile(x, y, z) != 0) player->connection->send(std::make_shared<TileUpdatePacket>(x, y, z, level));
	}
}

void PlayerConnection::handleUseItem(shared_ptr<UseItemPacket> packet)
{
	ServerLevel *level = server->getLevel(player->dimension);
	shared_ptr<ItemInstance> item = player->inventory->getSelected();
	bool informClient = false;
	bool blockHandled = false;
	int x = packet->getX();
	int y = packet->getY();
	int z = packet->getZ();
	int face = packet->getFace();
	player->resetLastActionTime();

	if (packet->getFace() == 255)
	{
		if (item == nullptr) return;
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
		{
			int iId = item->id;
			int iCount = item->count;
			int iAux = item->getAuxValue();
			int useItemInHand = 1;
			bool cancelled = FourKitBridge::FirePlayerInteract(
				player->entityId, 2,
				iId, iCount, iAux,
				0, 0, 0, 6, player->dimension,
				&useItemInHand);
			if (cancelled || !useItemInHand)
				return;
		}
#endif
		player->gameMode->useItem(player, level, item);
	}
	else if ((packet->getY() < server->getMaxBuildHeight() - 1) || (packet->getFace() != Facing::UP && packet->getY() < server->getMaxBuildHeight()))
	{
		if (synched && player->distanceToSqr(x + 0.5, y + 0.5, z + 0.5) < 8 * 8)
		{
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
			{
				int iId = item ? item->id : 0;
				int iCount = item ? item->count : 0;
				int iAux = item ? item->getAuxValue() : 0;
				int useItemInHand = 1;
				bool cancelled = FourKitBridge::FirePlayerInteract(
					player->entityId, 3 /* RIGHT_CLICK_BLOCK */,
					iId, iCount, iAux,
					x, y, z, face, player->dimension,
					&useItemInHand);
				if (cancelled || !useItemInHand)
				{
					informClient = true;
					goto skipUseItemOn;
				}
			}
#endif
			// Anti-cheat: block placement/use must pass server-side spawn protection.
			if (!server->isUnderSpawnProtection(level, x, y, z, player))
			{
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
				int placeX = x, placeY = y, placeZ = z;
				bool validFace = true;

				if      (face == 0) placeY--;
				else if (face == 1) placeY++;
				else if (face == 2) placeZ--;
				else if (face == 3) placeZ++;
				else if (face == 4) placeX--;
				else if (face == 5) placeX++;
				else                validFace = false;

				int oldTileId      = validFace ? level->getTile(placeX, placeY, placeZ) : 0;
				int oldTileData    = validFace ? level->getData(placeX, placeY, placeZ) : 0;
				int oldClickedId   = level->getTile(x, y, z);
				int oldClickedData = level->getData(x, y, z);
				int savedItemId    = item ? item->id    : 0;
				int savedItemCount = item ? item->count : 0;
#endif
				player->gameMode->useItemOn(player, level, item, x, y, z, face, packet->getClickX(), packet->getClickY(), packet->getClickZ(), false, &blockHandled);

#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
				if (validFace)
				{
					int newTileId    = level->getTile(placeX, placeY, placeZ);
					int newClickedId = level->getTile(x, y, z);

					int fireX = placeX, fireY = placeY, fireZ = placeZ;
					int againstX = x, againstY = y, againstZ = z;
					int revertId = oldTileId, revertData = oldTileData;
					bool shouldFire = false;

					if (newTileId != 0 && newTileId != oldTileId)
					{
						shouldFire = true;
					}
					else if (newClickedId != 0 && newClickedId != oldClickedId)
					{
						shouldFire = true;
						fireX = x; fireY = y; fireZ = z;
						revertId = oldClickedId; revertData = oldClickedData;
						againstX = x; againstY = y; againstZ = z;
						if      (face == 0) againstY++;
						else if (face == 1) againstY--;
						else if (face == 2) againstZ++;
						else if (face == 3) againstZ--;
						else if (face == 4) againstX++;
						else if (face == 5) againstX--;
					}

					if (shouldFire)
					{
						bool cancelled = FourKitBridge::FireBlockPlace(
							player->entityId, player->dimension,
							fireX, fireY, fireZ,
							againstX, againstY, againstZ,
							savedItemId, savedItemCount, true);

						if (cancelled)
						{
							level->setTileAndData(fireX, fireY, fireZ, revertId, revertData, Tile::UPDATE_ALL);
							auto &slot = player->inventory->items[player->inventory->selected];
							if (slot != nullptr)
							{
								slot->count = savedItemCount;
							}
							else if (savedItemId > 0 && savedItemId < 256 && Tile::tiles[savedItemId] != nullptr && savedItemCount > 0)
							{
								slot = std::make_shared<ItemInstance>(Tile::tiles[savedItemId], savedItemCount);
							}
							informClient = true;
						}
					}
				}
#endif
			}
		}

skipUseItemOn:
		informClient = true;
	}
	else
	{
		//player->connection->send(shared_ptr<ChatPacket>(new ChatPacket("\u00A77Height limit for building is " + server->maxBuildHeight)));
		informClient = true;
	}

	if (informClient)
	{

		player->connection->send(std::make_shared<TileUpdatePacket>(x, y, z, level));

		if (face == 0) y--;
		if (face == 1) y++;
		if (face == 2) z--;
		if (face == 3) z++;
		if (face == 4) x--;
		if (face == 5) x++;

		// 4J - Fixes an issue where pistons briefly disappear when retracting. The pistons themselves shouldn't have their change from being pistonBase_Id to  pistonMovingPiece_Id
		// directly sent to the client, as this will happen on the client as a result of it actioning (via a tile event) the retraction of the piston locally. However, by putting a switch
		// beside a piston and then performing an action on the side of it facing a piston, the following line of code will send a TileUpdatePacket containing the change to pistonMovingPiece_Id
		// to the client, and this packet is received before the piston retract action happens - when the piston retract then occurs, it doesn't work properly because the piston tile
		// isn't what it is expecting.
		if( level->getTile(x,y,z) != Tile::piston_extension_Id )
		{
			player->connection->send(std::make_shared<TileUpdatePacket>(x, y, z, level));
		}

	}

	item = player->inventory->getSelected();

	bool forceClientUpdate = false;
	if(item != nullptr && packet->getItem() == nullptr)
	{
		forceClientUpdate = true;
	}
	if (item != nullptr && item->count == 0)
	{
		player->inventory->items[player->inventory->selected] = nullptr;
		item = nullptr;
	}

	if (item == nullptr || item->getUseDuration() == 0)
	{
		player->ignoreSlotUpdateHack = true;
		player->inventory->items[player->inventory->selected] = ItemInstance::clone(player->inventory->items[player->inventory->selected]);
		Slot *s = player->containerMenu->getSlotFor(player->inventory, player->inventory->selected);
		player->containerMenu->broadcastChanges();
		player->ignoreSlotUpdateHack = false;

		if (forceClientUpdate || !ItemInstance::matches(player->inventory->getSelected(), packet->getItem()))
		{
			send(std::make_shared<ContainerSetSlotPacket>(player->containerMenu->containerId, s->index, player->inventory->getSelected()));
		}
	}

	//Migrate QuickEquip packet here instead
	if (item != nullptr && !blockHandled
		&& (item->getItem()->getBaseItemType() == Item::eBaseItemType_helmet
		|| item->getItem()->getBaseItemType() == Item::eBaseItemType_chestplate
		|| item->getItem()->getBaseItemType() == Item::eBaseItemType_leggings
		|| item->getItem()->getBaseItemType() == Item::eBaseItemType_boots)) {

		int slot = Mob::getEquipmentSlotForItem(item) - 1;

		auto item1 = item->clone(item);

		// If player is in survival mode
		if (!player->abilities.instabuild) { //
			// Equip the armor to the appropriate slot
			if (player->inventory->armor[slot] == nullptr) {
				player->inventory->removeItemNoUpdate(player->inventory->selected);
				player->inventory->setItem(36 + slot, item);
			}
			else {
				player->inventory->setItem(player->inventory->selected, player->inventory->armor[slot]);
				player->inventory->setItem(36 + slot, item);
			}
		}
		else {
			if (player->inventory->armor[slot] == nullptr) {
				player->inventory->setItem(36 + slot, item);
				//hacky fix for ghost item
				player->inventory->setItem(player->inventory->selected, item1);
			}
			else {
				player->inventory->setItem(player->inventory->selected, player->inventory->armor[slot]);
				player->inventory->setItem(36 + slot, item);
			}
		}
	}

}

void PlayerConnection::onDisconnect(DisconnectPacket::eDisconnectReason reason, void *reasonObjects)
{
	EnterCriticalSection(&done_cs);
	if( done )
	{
		LeaveCriticalSection(&done_cs);
		return;
	}
	bool fourKitHandledQuit = false;
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
	ServerRuntime::ServerLogManager::OnPlayerDisconnected(
		getLogSmallId(),
		(player != NULL) ? player->name : std::wstring(),
		reason,
		false);
	fourKitHandledQuit = FourKitBridge::FirePlayerQuit(player->entityId);
#endif

	done = true;
	LeaveCriticalSection(&done_cs);

	server->getPlayers()->queueDisconnect(player, static_cast<int>(reason),
		L"", getWasKicked(), fourKitHandledQuit);
}

void PlayerConnection::onUnhandledPacket(shared_ptr<Packet> packet)
{
	//    logger.warning(getClass() + " wasn't prepared to deal with a " + packet.getClass());
	disconnect(DisconnectPacket::eDisconnect_UnexpectedPacket);
}

void PlayerConnection::send(shared_ptr<Packet> packet)
{
    if( connection->getSocket() != nullptr )
	{
		if( !server->getPlayers()->canReceiveAllPackets( player ) )
		{
			// Check if we are allowed to send this packet type
			if( !Packet::canSendToAnyClient(packet) )
			{
				//wprintf(L"Not the systems primary player, so not sending them a packet : %ls / %d\n", player->name.c_str(), packet->getId() );
				return;
			}
		}
		connection->send(packet);
	}
}

// 4J Added
void PlayerConnection::queueSend(shared_ptr<Packet> packet)
{
	if( connection->getSocket() != nullptr )
	{
		if( !server->getPlayers()->canReceiveAllPackets( player ) )
		{
			// Check if we are allowed to send this packet type
			if( !Packet::canSendToAnyClient(packet) )
			{
				//wprintf(L"Not the systems primary player, so not queueing them a packet : %ls\n", connection->getSocket()->getPlayer()->GetGamertag() );
				return;
			}
		}
		connection->queueSend(packet);
	}
}

void PlayerConnection::handleSetCarriedItem(shared_ptr<SetCarriedItemPacket> packet)
{
	if (packet->slot < 0 || packet->slot >= Inventory::getSelectionSize())
	{
		//        logger.warning(player.name + " tried to set an invalid carried item");
		return;
	}
	player->inventory->selected = packet->slot;
	player->resetLastActionTime();
}

void PlayerConnection::handleChat(shared_ptr<ChatPacket> packet)
{
	if (packet->m_stringArgs.empty()) return;
	wstring message = trimString(packet->m_stringArgs[0]);
	if (message.length() > SharedConstants::maxChatLength)
	{
		disconnect(DisconnectPacket::eDisconnect_None); // or a specific reason
		return;
	}
	// Optional: validate characters (acceptableLetters)
	if (message.length() > 0 && message[0] == L'/')
	{
		handleCommand(message);
		return;
	}
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
	{
		std::wstring formatted;
        if (!FourKitBridge::FirePlayerChat(player->entityId, message, formatted))
		{
			if (formatted.empty())
				formatted = L"<" + player->name + L"> " + message;
			server->getPlayers()->broadcastAll(std::make_shared<ChatPacket>(formatted));
		}
	}
#else
	wstring formatted = L"<" + player->name + L"> " + message;
	server->getPlayers()->broadcastAll(shared_ptr<ChatPacket>(new ChatPacket(formatted)));
#endif
	chatSpamTickCount += SharedConstants::TICKS_PER_SECOND;
	if (chatSpamTickCount > SharedConstants::TICKS_PER_SECOND * 10)
	{
		disconnect(DisconnectPacket::eDisconnect_None); // spam
	}
}

void PlayerConnection::handleCommand(const wstring& message)
{
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
	std::wstring commandLine = message;
	if (FourKitBridge::FireCommandPreprocess(player->entityId, commandLine, commandLine))
		return;
	if (FourKitBridge::HandlePlayerCommand(player->entityId, commandLine))
		return;
#endif
	wstringstream ss(message.substr(1));
	wstring cmd;
	ss >> cmd;

	ServerLevel *level = server->getLevel(player->dimension);

if (cmd == L"tp" || cmd == L"teleport")
{

	if (!app.GetGameHostOption(eGameHostOption_CheatsEnabled))
		{
			warn(L"Cheats are not enabled on this server.");
			return;
		}

    if (!player->hasPermission(eGameCommand_Teleport))
    {
        warn(L"You do not have permission to use this command.");
        return;
    }

    wstring arg1, arg2, arg3, arg4, arg5, arg6;
    ss >> arg1 >> arg2 >> arg3 >> arg4 >> arg5 >> arg6;
    shared_ptr<ServerPlayer> target;
    shared_ptr<ServerPlayer> destination;
    if (arg1.empty())
    {
        warn(L"Usage: /tp [player] <target_player>");
        warn(L"Usage: /tp [player] <x> <y> <z> [y_rot] [x_rot]");
        return;
    }

    auto isCoord = [](const wstring& s) -> bool {
        if (s.empty()) return false;
        for (size_t i = 0; i < s.size(); i++)
            if (!iswdigit(s[i]) && s[i] != L'-' && s[i] != L'.') return false;
        return true;
    };

    bool arg2IsCoord = isCoord(arg2);
    if (!arg2IsCoord && !arg2.empty())
    {
        target = server->getPlayers()->getPlayer(arg1);
        destination = server->getPlayers()->getPlayer(arg2);
        if (target && destination)
        {
            shared_ptr<GameCommandPacket> packet = TeleportCommand::preparePacket(
                target->getXuid(), destination->getXuid());
            server->getCommandDispatcher()->performCommand(
                player, eGameCommand_Teleport, packet->data);
        }
        else
        {
            warn(L"Player not found.");
        }
    }
    else
    {
        wstring sx, sy, sz, sYRot, sXRot;
        shared_ptr<ServerPlayer> tpTarget;
        if (arg2IsCoord)
        {
            tpTarget = player;
            sx    = arg1;
            sy    = arg2;
            sz    = arg3;
            sYRot = arg4;
            sXRot = arg5;
        }
        else
        {
            tpTarget = server->getPlayers()->getPlayer(arg1);
            sx    = arg2;
            sy    = arg3;
            sz    = arg4;
            sYRot = arg5;
            sXRot = arg6;
        }

        if (!tpTarget)
        {
            warn(L"Player not found.");
            return;
        }

        if (sx.empty() || sy.empty() || sz.empty())
        {
            warn(L"Usage: /tp [player] <x> <y> <z> [y_rot] [x_rot]");
            return;
        }

        float x = stof(sx);
        float y = stof(sy);
        float z = stof(sz);
        byte yRot = sYRot.empty()
            ? static_cast<byte>(tpTarget->yRot)
            : static_cast<byte>(stoi(sYRot) & 0xFF);
        byte xRot = sXRot.empty()
            ? static_cast<byte>(tpTarget->xRot)
            : static_cast<byte>(stoi(sXRot) & 0xFF);

        shared_ptr<GameCommandPacket> gamePacket = TeleportCommand::preparePacket(
            tpTarget->getXuid(), x, y, z, yRot, xRot);
        server->getCommandDispatcher()->performCommand(tpTarget, eGameCommand_Teleport, gamePacket->data);
	}
} else if (cmd == L"time")
{

	if (!app.GetGameHostOption(eGameHostOption_CheatsEnabled))
		{
			warn(L"Cheats are not enabled on this server.");
			return;
		}

    if (!player->hasPermission(eGameCommand_Time))
    {
        warn(L"You do not have permission to use this command.");
        return;
    }

    wstring action;
    ss >> action;
    if (action.empty())
    {
        warn(L"Usage: /time <set|add|query> ...");
        warn(L"  /time set <day|night|noon|midnight|sunrise|sunset|0-24000>");
        warn(L"  /time add <amount>");
        warn(L"  /time query <daytime|gametime|day>");
        return;
    }

    if (action == L"set")
    {
        wstring timeVal;
        ss >> timeVal;
        if (timeVal.empty())
        {
            warn(L"Usage: /time set <day|night|noon|midnight|sunrise|sunset|0-24000>");
            return;
        }

        static const unordered_map<wstring, int> namedTimes = {
            { L"day",       1000  },
            { L"noon",      6000  },
            { L"sunset",   12000  },
            { L"night",    13000  },
            { L"midnight", 18000  },
            { L"sunrise",  23000  },
        };

        int ticks = -1;
        auto it = namedTimes.find(timeVal);
        if (it != namedTimes.end())
        {
            ticks = it->second;
        }
        else
        {
            try {
                size_t pos;
                ticks = stoi(timeVal, &pos);
                if (pos != timeVal.size() || ticks < 0 || ticks > 24000)
                {
                    warn(L"Time value must be between 0 and 24000, or a named time.");
                    return;
                }
            }
            catch (...) {
                warn(L"Unknown time value: " + timeVal);
                warn(L"Usage: /time set <day|night|noon|midnight|sunrise|sunset|0-24000>");
                return;
            }
        }

        shared_ptr<GameCommandPacket> packet = TimeCommand::preparePacket(ticks);
        server->getCommandDispatcher()->performCommand(player, eGameCommand_Time, packet->data);
        info(L"Time set to " + timeVal + L" (" + to_wstring(ticks) + L" ticks).");
    }
    else if (action == L"add")
    {
        wstring amountStr;
        ss >> amountStr;
        if (amountStr.empty())
        {
            warn(L"Usage: /time add <amount>");
            return;
        }

        try {
            size_t pos;
            int amount = stoi(amountStr, &pos);
            if (pos != amountStr.size() || amount < 1)
            {
                warn(L"Amount must be a positive integer.");
                return;
            }

            int currentTicks = server->getCommandSenderWorld()->getTimeOfDay(0) * 1000;
            int newTicks = (currentTicks + amount) % 24000;
            shared_ptr<GameCommandPacket> packet = TimeCommand::preparePacket(newTicks);
            server->getCommandDispatcher()->performCommand(player, eGameCommand_Time, packet->data);
            info(L"Added " + to_wstring(amount) + L" ticks. Time is now " + to_wstring(newTicks) + L".");
        }
        catch (...) {
            warn(L"Invalid amount: " + amountStr);
        }
    }
    else if (action == L"query")
    {
        wstring queryType;
        ss >> queryType;
        if (queryType.empty())
        {
            warn(L"Usage: /time query <daytime|gametime|day>");
            return;
        }

        int currentTicks = server->getCommandSenderWorld()->getTimeOfDay(0) * 1000;
        if (queryType == L"daytime")
        {
            info(L"The current daytime is " + to_wstring(currentTicks % 24000) + L" ticks.");
        }
        else if (queryType == L"gametime")
        {
            info(L"The total game time is " + to_wstring(currentTicks) + L" ticks.");
        }
        else if (queryType == L"day")
        {
            info(L"The current day is " + to_wstring(currentTicks / 24000) + L".");
        }
        else
        {
            warn(L"Unknown query type: " + queryType);
            warn(L"Usage: /time query <daytime|gametime|day>");
        }
    }
    else
    {
        warn(L"Unknown action: " + action);
        warn(L"Usage: /time <set|add|query> ...");
    }
}
	else if (cmd == L"kill")
	{
		if (!app.GetGameHostOption(eGameHostOption_CheatsEnabled))
		{
			warn(L"Cheats are not enabled on this server.");
			return;
		}

		if (!player->hasPermission(eGameCommand_Kill))
		{
			warn(L"You do not have permission to use this command.");
			return;
		}

		wstring targetName;
		ss >> targetName;

		if (targetName.empty())
		{

			server->getCommandDispatcher()->performCommand(player, eGameCommand_Kill, byteArray());
		}
		else
		{

			ByteArrayOutputStream baos;
			DataOutputStream dos(&baos);
			dos.writeUTF(targetName);
			byteArray data = baos.toByteArray();
			server->getCommandDispatcher()->performCommand(player, eGameCommand_Kill, data);
		}
	}
	else if (cmd == L"toggledownfall")
	{
		if (!app.GetGameHostOption(eGameHostOption_CheatsEnabled))
		{
			warn(L"Cheats are not enabled on this server.");
			return;
		}

		if (!player->hasPermission(eGameCommand_ToggleDownfall))
		{
			warn(L"You do not have permission to use this command.");
			return;
		}
		shared_ptr<GameCommandPacket> packet = ToggleDownfallCommand::preparePacket();
		server->getCommandDispatcher()->performCommand(player, eGameCommand_ToggleDownfall, packet->data);
	} else if (cmd == L"gamemode") {


		if (!app.GetGameHostOption(eGameHostOption_CheatsEnabled))
		{
			warn(L"Cheats are not enabled on this server.");
			return;
		}

		if (!player->hasPermission(eGameCommand_GameMode))
		{
			warn(L"You do not have permission to use this command.");
			return;
		}
    	wstring modeStr, targetName;
    	ss >> modeStr >> targetName;
    	if (modeStr.empty()) {
        	warn(L"Usage: /gamemode <mode> [player]");
        	return;
    	}

    	int mode = -1;
    	if      (modeStr == L"0" || modeStr == L"s" || modeStr == L"survival")
        	mode = 0;
    	else if (modeStr == L"1" || modeStr == L"c" || modeStr == L"creative")
        	mode = 1;
    	else if (modeStr == L"2" || modeStr == L"a" || modeStr == L"adventure")
        	mode = 2;
        else if (modeStr == L"3" || modeStr == L"spectator")
            mode = 3;
    	else {
        	warn(L"Unknown game mode: " + modeStr);
        	return;
    	}

    	shared_ptr<ServerPlayer> target;
    	if (targetName.empty()) {
        	target = player;
    	} else {
        	target = server->getPlayers()->getPlayer(targetName);
        	if (!target) {
            	warn(L"Player not found: " + targetName);
            	return;
        	}
    	}

    	shared_ptr<GameCommandPacket> packet = GameModeCommand::preparePacket(target, mode);
    	server->getCommandDispatcher()->performCommand(player, eGameCommand_GameMode, packet->data);
	} else if (cmd == L"give") {

		if (!app.GetGameHostOption(eGameHostOption_CheatsEnabled))
		{
			warn(L"Cheats are not enabled on this server.");
			return;
		}

		if (!player->hasPermission(eGameCommand_Give))
		{
			warn(L"You do not have permission to use this command.");
			return;
		}

    	wstring targetName, itemStr, amountStr, auxStr;
    	ss >> targetName >> itemStr >> amountStr >> auxStr;
    	if (targetName.empty() || itemStr.empty()) {
        	warn(L"Usage: /give <player> <item_id>|minecraft:<item_name> [amount] [data]");
        	return;
    	}

    	shared_ptr<ServerPlayer> target = server->getPlayers()->getPlayer(targetName);
    	if (!target) {
        	warn(L"Player not found: " + targetName);
        	return;
    	}
		int item = 0;
    	int amount = 1, aux = 0;
    	try {
        	item = itemStr.find(L"minecraft:") == 0 ? GetItemIdByName(itemStr.substr(10)) : std::stoi(itemStr);
        	if (!amountStr.empty()) amount = std::stoi(amountStr);
        	if (!auxStr.empty()) aux = std::stoi(auxStr);
    	} catch (...) {
        	warn(L"Invalid item ID/Name or amount");
        	return;
    	}

    	shared_ptr<GameCommandPacket> packet = GiveItemCommand::preparePacket(target, item, amount, aux);
    	server->getCommandDispatcher()->performCommand(player, eGameCommand_Give, packet->data);
	} else if (cmd == L"setblock") {
	    if (!app.GetGameHostOption(eGameHostOption_CheatsEnabled))
        {
            warn(L"Cheats are not enabled on this server.");
            return;
        }

        if (!player->hasPermission(eGameCommand_Give))
        {
            warn(L"You do not have permission to use this command.");
            return;
        }

        std::wstring strX, strY, strZ, tileStr;
        ss >> strX >> strY >> strZ >> tileStr;

        auto parseCoord = [](const std::wstring& str, double playerPos) -> int {
            if (str.empty()) return 0;

            if (str[0] == L'~')
            {
                int base = static_cast<int>(floor(playerPos));
                if (str.length() > 1)
                {
                    base += std::wcstol(str.substr(1).c_str(), nullptr, 10);
                }
                return base;
            }

            return static_cast<int>(std::wcstol(str.c_str(), nullptr, 10));
        };

        int blockX = parseCoord(strX, player->x);
        int blockY = parseCoord(strY, player->y);
        int blockZ = parseCoord(strZ, player->z);

        if (blockY >= 0 && blockY < 256)
        {
            int tile = 0;
            try
            {
                tile = tileStr.find(L"minecraft:") == 0 ? GetItemIdByName(tileStr.substr(10)) : std::stoi(tileStr);

                if (!(tile >= 0 && tile < 256 && Tile::tiles[tile] != nullptr))
                    throw "You can't setblock an item... Try with a tile";
            }
            catch (...)
            {
                warn(L"Invalid block ID/Name or amount");
                return;
            }

            level->setTileAndUpdate(blockX, blockY, blockZ, tile);
            info(L"Successfully placed block.");
        }
	} else if (cmd == L"fill") {
	    // this is pretty much a copy of setblock but instead of pasting a block alone we normalize each points and place the blocks one by one in
		// the world using the imbricated for loop at the bottom
		if (!app.GetGameHostOption(eGameHostOption_CheatsEnabled))
        {
            warn(L"Cheats are not enabled on this server.");
            return;
        }

        if (!player->hasPermission(eGameCommand_Give))
        {
            warn(L"You do not have permission to use this command.");
            return;
        }

        std::wstring posX1, posY1, posZ1, posX2, posY2, posZ2, tileStr;
        ss >> posX1 >> posY1 >> posZ1 >> posX2 >> posY2 >> posZ2 >> tileStr;

        auto parseCoord = [](const std::wstring& str, double playerPos) -> int {
            if (str.empty()) return 0;

            if (str[0] == L'~')
            {
                int base = static_cast<int>(floor(playerPos));
                if (str.length() > 1)
                {
                    base += std::wcstol(str.substr(1).c_str(), nullptr, 10);
                }
                return base;
            }

            return static_cast<int>(std::wcstol(str.c_str(), nullptr, 10));
        };

        int blockX1 = parseCoord(posX1, player->x);
        int blockY1 = parseCoord(posY1, player->y);
        int blockZ1 = parseCoord(posZ1, player->z);

        int blockX2 = parseCoord(posX2, player->x);
        int blockY2 = parseCoord(posY2, player->y);
        int blockZ2 = parseCoord(posZ2, player->z);

        int minX = min(blockX1, blockX2);
        int maxX = max(blockX1, blockX2);
        int minY = max(0, min(blockY1, blockY2));
        int maxY = min(255, max(blockY1, blockY2));
        int minZ = min(blockZ1, blockZ2);
        int maxZ = max(blockZ1, blockZ2);

        // Limit fill to 32k because if you try to do too many you could certainly break the game, and its on par with java
        int volume = (maxX - minX + 1) * (maxY - minY + 1) * (maxZ - minZ + 1);
        if (volume > 32768)
        {
            warn(L"Too many blocks in specified area (max 32768)");
            return;
        }

        int tile = 0;
        try
        {
            if (tileStr.find(L"minecraft:") == 0)
            {
                tile = GetItemIdByName(tileStr.substr(10));
            }
            else
            {
                tile = static_cast<int>(std::wcstol(tileStr.c_str(), nullptr, 10));
            }

            if (!(tile >= 0 && tile < 256 && Tile::tiles[tile] != nullptr))
            {
                warn(L"Invalid Tile name or ID.");
                return;
            }
        }
        catch (...)
        {
            warn(L"Invalid Tile name or ID.");
            return;
        }

        for (int x = minX; x <= maxX; ++x)
        {
            for (int y = minY; y <= maxY; ++y)
            {
                for (int z = minZ; z <= maxZ; ++z)
                {
                    level->setTileAndUpdate(x, y, z, tile);
                }
            }
        }
        wstring successMessage = L"Successfully filled " + to_wstring(volume) + L" blocks.";
        info(successMessage);
	} else if (cmd == L"summon") {
	    if (!app.GetGameHostOption(eGameHostOption_CheatsEnabled))
        {
            warn(L"Cheats are not enabled on this server.");
            return;
        }

        if (!player->hasPermission(eGameCommand_Give))
        {
            warn(L"You do not have permission to use this command.");
            return;
        }

        std::wstring entityName, strX, strY, strZ;
        ss >> entityName;

        if (entityName.empty())
        {
            warn(L"Usage: /summon <entityName> [x] [y] [z]");
            return;
        }

        ss >> strX >> strY >> strZ;

        auto parseCoord = [](const std::wstring& str, double playerPos) -> double {
            if (str.empty()) return playerPos;

            if (str[0] == L'~')
            {
                double base = playerPos;
                if (str.length() > 1)
                {
                    base += std::wcstod(str.substr(1).c_str(), nullptr);
                }
                return base;
            }

            return std::wcstod(str.c_str(), nullptr);
        };

        double spawnX = parseCoord(strX, player->x);
        double spawnY = parseCoord(strY, player->y);
        double spawnZ = parseCoord(strZ, player->z);

        if (entityName.find(L"minecraft:") == 0)
        {
            entityName = entityName.substr(10);
        }

        shared_ptr<Entity> newEntity = EntityIO::newEntity(entityName, level);

        if (newEntity != nullptr)
        {
            newEntity->moveTo(spawnX, spawnY, spawnZ, Mth::wrapDegrees(level->random->nextFloat() * 360.0f), 0.0f);

            if (newEntity->instanceof(eTYPE_MOB))
            {
                shared_ptr<Mob> mob = dynamic_pointer_cast<Mob>(newEntity);
                newEntity->setDespawnProtected();
                mob->yHeadRot = mob->yRot;
                mob->yBodyRot = mob->yRot;

                mob->finalizeMobSpawn(nullptr, 0);
            }

            level->addEntity(newEntity);
            info(L"Summoned " + entityName + L".");
        }
        else
        {
            warn(L"Unknown entity or failed to summon.");
        }
    } else if (cmd == L"seed") {
        if (!player->hasPermission(eGameCommand_Give))
        {
            warn(L"You do not have permission to use this command.");
            return;
        }

        info(L"Current seed: " + to_wstring(level->getLevelData()->getSeed()) + L".");
    } else if (cmd == L"setworldspawn") {

        if (!app.GetGameHostOption(eGameHostOption_CheatsEnabled))
        {
            warn(L"Cheats are not enabled on this server.");
            return;
        }

        if (!player->hasPermission(eGameCommand_Give))
        {
            warn(L"You do not have permission to use this command.");
            return;
        }

        int dim = level->dimension->id;

        if (dim != 0)
        {
            warn(L"You can't set the world spawn outside of the overworld!");
        }
        else
        {
            std::wstring posX, posY, posZ;
            ss >> posX >> posY >> posZ;

            auto parseCoord = [](const std::wstring &str, double playerPos) -> double {
                if (str.empty())
                {
                    return playerPos;
                }

                if (str[0] == L'~')
                {
                    double base = playerPos;
                    if (str.length() > 1)
                    {
                        base += std::wcstod(str.substr(1).c_str(), nullptr);
                    }
                    return base;
                }

                return std::wcstod(str.c_str(), nullptr);
            };

            double spawnX = parseCoord(posX, player->x);
            double spawnY = parseCoord(posY, player->y);
            double spawnZ = parseCoord(posZ, player->z);

            level->getLevelData()->setSpawn(spawnX, spawnY, spawnZ);

            info(L"World spawn has been set to X: " + to_wstring(spawnX) + L" Y: " + to_wstring(spawnY) + L" Z: " + to_wstring(spawnZ));
        }
    } else if (cmd == L"spawnpoint") {
        std::wstring targetName, posX, posY, posZ;
        ss >> targetName >> posX >> posY >> posZ;

       	shared_ptr<ServerPlayer> targetPlayer;
       	if (targetName.empty()) {
           	targetPlayer = player;
       	} else {
           	targetPlayer = server->getPlayers()->getPlayer(targetName);
           	if (!targetPlayer) {
               	warn(L"Player not found: " + targetName);
               	return;
           	}
       	}

        auto parseCoord = [](const std::wstring &str, double playerPos) -> double {
            if (str.empty())
            {
                return playerPos;
            }

            if (str[0] == L'~')
            {
                double base = playerPos;
                if (str.length() > 1)
                {
                    base += std::wcstod(str.substr(1).c_str(), nullptr);
                }
                return base;
            }

            return std::wcstod(str.c_str(), nullptr);
        };

        double spawnX = parseCoord(posX, player->x);
        double spawnY = parseCoord(posY, player->y);
        double spawnZ = parseCoord(posZ, player->z);

        Pos *newSpawn = new Pos(spawnX, spawnY, spawnZ);

        targetPlayer->setRespawnPosition(newSpawn, true);

        info(L"Set " + targetPlayer->getName() + L"'s spawn point to " + to_wstring(spawnX) + L", " + to_wstring(spawnY) + L", " + to_wstring(spawnZ));
    }
    else if (cmd == L"xp")
    {
        if (!app.GetGameHostOption(eGameHostOption_CheatsEnabled))
        {
            warn(L"Cheats are not enabled on this server.");
            return;
        }

        if (!player->hasPermission(eGameCommand_Give))
        {
            warn(L"You do not have permission to use this command.");
            return;
        }

        std::wstring arg1, arg2, arg3, arg4;
        ss >> arg1 >> arg2 >> arg3 >> arg4;

        if (arg1.empty())
        {
            warn(L"Usage: /xp <amount[L]> [player]");
            warn(L"OR: /xp [player] <add|set> <amount> <levels|points>");
            return;
        }

        shared_ptr<ServerPlayer> targetPlayer = player;
        bool isLevel = false;
        int amount = 0;
        bool isSet = false;

        if (arg2 == L"add" || arg2 == L"set")
        {
            targetPlayer = server->getPlayers()->getPlayer(arg1);
            if (!targetPlayer)
            {
                warn(L"Player not found: " + arg1);
                return;
            }

            isSet = (arg2 == L"set");
            amount = static_cast<int>(std::wcstol(arg3.c_str(), nullptr, 10));
            isLevel = (arg4 == L"levels" || arg4 == L"l" || arg4 == L"L");
        }

        // Old java syntax for convenience
        else
        {
            std::wstring amountStr = arg1;

            if (!amountStr.empty() && (amountStr.back() == L'L' || amountStr.back() == L'l'))
            {
                isLevel = true;
                amountStr.pop_back();
            }

            amount = static_cast<int>(std::wcstol(amountStr.c_str(), nullptr, 10));

            if (!arg2.empty())
            {
                targetPlayer = server->getPlayers()->getPlayer(arg2);
                if (!targetPlayer)
                {
                    warn(L"Player not found: " + arg2 + L".");
                    return;
                }
            }
        }

        if (isLevel)
        {
            if (isSet)
            {
                targetPlayer->experienceLevel = amount;
                targetPlayer->experienceProgress = 0.0f;
                targetPlayer->giveExperienceLevels(0);
            }
            else
            {
                targetPlayer->giveExperienceLevels(amount);
            }
        }
        else
        {
            if (isSet)
            {
                targetPlayer->totalExperience = amount;
                targetPlayer->experienceLevel = 0;
                targetPlayer->experienceProgress = 0.0f;
                targetPlayer->giveExperienceLevels(0);
            }
            else
            {
                targetPlayer->totalExperience += amount;
                targetPlayer->giveExperienceLevels(0);
            }
        }

        info(L"Gave XP to " + targetPlayer->getName());
    }
    else if (cmd == L"difficulty")
    {
        if (!app.GetGameHostOption(eGameHostOption_CheatsEnabled))
        {
            warn(L"Cheats are not enabled on this server.");
            return;
        }

        if (!player->hasPermission(eGameCommand_Give))
        {
            warn(L"You do not have permission to use this command.");
            return;
        }

        auto difficultyString = [](int difficulty) -> std::wstring
        {
            switch (difficulty)
            {
            case 0:
                return L"Peaceful";
            case 1:
                return L"Easy";
            case 2:
                return L"Normal";
            case 3:
                return L"Hard";
            default:
                return L"Unknown";
            }
        };

        std::wstring newDifficulty;

        ss >> newDifficulty;

        if (newDifficulty.empty())
        {
            info(L"Current difficulty is " + difficultyString(level->difficulty) + L".");
            return;
        }

        int diffValue = -1;

        if (newDifficulty == L"peaceful" || newDifficulty == L"0")
        {
            diffValue = 0;
        }
        else if (newDifficulty == L"easy" || newDifficulty == L"1")
        {
            diffValue = 1;
        }
        else if (newDifficulty == L"normal" || newDifficulty == L"2")
        {
            diffValue = 2;
        }
        else if (newDifficulty == L"hard"  || newDifficulty == L"3")
        {
            diffValue = 3;
        }
        else
        {
            warn(L"This difficulty type: " + newDifficulty + L" Does not exist.");
            warn(L"Supported difficulties are: peaceful, easy, normal, hard.");
            return;
        }

        app.SetGameHostOption(eGameHostOption_Difficulty, diffValue);

        /*
        if (level->getLevelData() != nullptr)
        {
            level->getLevelData()->setDifficulty(diffValue);
        }
        */

        level->difficulty = diffValue;

        info(L"Level difficulty updated to " + newDifficulty);
    }
    else if (cmd == L"effect")
    {
        // Note: Most of the logic is stolen from EffectCommand.cpp, everything was commented but seems like its working at least... Thanks 4J i guess ?
        if (!app.GetGameHostOption(eGameHostOption_CheatsEnabled))
        {
            warn(L"Cheats are not enabled on this server.");
            return;
        }

        if (!player->hasPermission(eGameCommand_Give))
        {
            warn(L"You do not have permission to use this command.");
            return;
        }

        std::wstring action, targetOrEffect, effectStr, durationStr, ampStr;
        ss >> action;

        if (action.empty())
        {
            warn(L"Usage: /effect <give|clear> [player] <effectId|name> <seconds> <amplifier>");
            return;
        }

        shared_ptr<ServerPlayer> targetPlayer = player;

        if (action == L"clear")
        {
            if (!app.GetGameHostOption(eGameHostOption_CheatsEnabled))
            {
                warn(L"Cheats are not enabled on this server.");
                return;
            }

            if (!player->hasPermission(eGameCommand_Give))
            {
                warn(L"You do not have permission to use this command.");
                return;
            }

            std::wstring possiblePlayer;
            ss >> possiblePlayer;

            if (!possiblePlayer.empty())
            {
                targetPlayer = server->getPlayers()->getPlayer(possiblePlayer);
                if (!targetPlayer)
                {
                    warn(L"Player not found: " + possiblePlayer);
                    return;
                }
            }

            targetPlayer->removeAllEffects();
            info(L"Cleared all effects from " + targetPlayer->getName() + L".");
            return;
        }

        if (action == L"give")
        {
            ss >> targetOrEffect;

            if (targetOrEffect.empty())
            {
                warn(L"Usage: /effect give <player> <effectId|name> <seconds> <amplifier>");
                return;
            }

            shared_ptr<ServerPlayer> foundPlayer = server->getPlayers()->getPlayer(targetOrEffect);
            if (foundPlayer != nullptr)
            {
                targetPlayer = foundPlayer;
                ss >> effectStr >> durationStr >> ampStr;
            }
            else
            {
                effectStr = targetOrEffect;
                ss >> durationStr >> ampStr;
            }

            if (effectStr.empty())
            {
                warn(L"Please specify an effect ID or name.");
                return;
            }

            if (effectStr.find(L"minecraft:") == 0)
            {
                effectStr = effectStr.substr(10);
            }

            int effectId = static_cast<int>(std::wcstol(effectStr.c_str(), nullptr, 10));

            if (effectId == 0)
            {
                effectId = MobEffect::getEffectIdByCanonicalName(effectStr);
            }

            int seconds = durationStr.empty() ? 30 : static_cast<int>(std::wcstol(durationStr.c_str(), nullptr, 10));
            int amplifier = ampStr.empty() ? 0 : static_cast<int>(std::wcstol(ampStr.c_str(), nullptr, 10));

            int durationTicks = seconds * 20;

            if (effectId > 0 && effectId < MobEffect::NUM_EFFECTS && MobEffect::effects[effectId] != nullptr)
            {
                if (seconds == 0)
                {
                    targetPlayer->removeEffect(effectId);
                    info(L"Removed effect from " + targetPlayer->getName() + L".");
                }
                else
                {
                    targetPlayer->addEffect(new MobEffectInstance(effectId, durationTicks, amplifier));
                    info(L"Applied effect " + effectStr + L" (ID " + to_wstring(effectId) + L") to " + targetPlayer->getName() + L".");
                }
            }
            else
            {
                warn(L"Invalid or unknown effect: " + effectStr);
            }
        }
        else
        {
            warn(L"Unknown action. Use give or clear.");
        }
    }
    else if (cmd == L"kick")
    {
        if (!app.GetGameHostOption(eGameHostOption_CheatsEnabled))
        {
            warn(L"Cheats are not enabled on this server.");
            return;
        }

        if (!player->hasPermission(eGameCommand_Give))
        {
            warn(L"You do not have permission to use this command.");
            return;
        }

        std::wstring targetPlayer, confirmationSelfKick;

        ss >> targetPlayer;

        if (targetPlayer.empty())
        {
            warn(L"Usage: /kick <player>");
            return;
        }

        ss >> confirmationSelfKick;

        bool imSureGoAhead = (confirmationSelfKick == L"im100%sure");

        shared_ptr<ServerPlayer> foundPlayer = server->getPlayers()->getPlayer(targetPlayer);

        // Note: I added this because in some specific case kicking yourself can be helpful
        // Maybe the message could be tweaked a bit.. Idk, edit it if you have a better idea than me

        if (player == foundPlayer && !imSureGoAhead)
        {
            info(L"I don't think trying to kick yourself is a great idea honestly...");
            info(L"(pass im100%sure as a 2nd argument if you are a 100% sure)");
            return;
        }

        foundPlayer->connection->setWasKicked();

        foundPlayer->connection->send(
            std::make_shared<DisconnectPacket>(DisconnectPacket::eDisconnect_Kicked));

        server->getPlayers()->kickPlayerByShortId(foundPlayer->connection->getNetworkPlayer()->GetSmallId());

        shared_ptr<ChatPacket> kickMessage(
            std::make_shared<ChatPacket>(
                L"Player " + foundPlayer->getName() + L" was kicked."));
        server->getPlayers()->broadcastAll(kickMessage);
    }
    else if (cmd == L"enchant")
    {
        if (!app.GetGameHostOption(eGameHostOption_CheatsEnabled))
        {
            warn(L"Cheats are not enabled on this server.");
            return;
        }

        if (!player->hasPermission(eGameCommand_Give))
        {
            warn(L"You do not have permission to use this command.");
            return;
        }

        std::wstring idStr, levelStr;
        ss >> idStr >> levelStr;

        if (idStr.empty())
        {
            warn(L"Usage: /enchant <enchantment> [level]");
            return;
        }

        wchar_t *endPtr = nullptr;
        int enchantmentId = static_cast<int>(std::wcstol(idStr.c_str(), &endPtr, 10));

        if (endPtr == idStr.c_str())
        {
            enchantmentId = Enchantment::getEnchantmentIdByCanonicalName(idStr);
        }

        int enchantmentLevel = levelStr.empty() ? 1 : static_cast<int>(std::wcstol(levelStr.c_str(), nullptr, 10));

        shared_ptr<ItemInstance> selectedItem = player->getSelectedItem();

        if (selectedItem == nullptr)
        {
            warn(L"You have to hold an item! (Why would you want to enchant nothing ?)");
            return;
        }

        if (enchantmentId < 0 || enchantmentId >= 256 || Enchantment::enchantments[enchantmentId] == nullptr)
        {
            warn(L"Enchantment not found: " + idStr);
            return;
        }

        Enchantment *e = Enchantment::enchantments[enchantmentId];
        if (!e->canEnchant(selectedItem))
        {
            warn(L"This item cannot be enchanted with " + Enchantment::getEnchantmentName(e, enchantmentLevel) + L".");
            return;
        }

        if (selectedItem->hasTag())
        {
            ListTag<CompoundTag> *enchantmentTags = selectedItem->getEnchantmentTags();
            if (enchantmentTags != nullptr)
            {
                for (int i = 0; i < enchantmentTags->size(); i++)
                {
                    int type = enchantmentTags->get(i)->getShort((wchar_t *)ItemInstance::TAG_ENCH_ID);

                    if (type >= 0 && type < 256 && Enchantment::enchantments[type] != nullptr)
                    {
                        Enchantment *existing = Enchantment::enchantments[type];
                        if (!existing->isCompatibleWith(e))
                        {
                            warn(L"Enchantment incompatibility!" + Enchantment::getEnchantmentName(e, enchantmentLevel) + L" cannot be combined with existing enchantment.");
                            return;
                        }
                    }
                }
            }
        }

        selectedItem->enchant(e, enchantmentLevel);

        info(L"Enchantment applied: " + Enchantment::getEnchantmentName(e, enchantmentLevel) + L".");
    }
    else if (cmd == L"op")
    {
        if (!app.GetGameHostOption(eGameHostOption_CheatsEnabled))
        {
            warn(L"Cheats are not enabled on this server.");
            return;
        }

        if (!player->hasPermission(eGameCommand_Give))
        {
            warn(L"You do not have permission to use this command.");
            return;
        }

        std::wstring targetName;
        ss >> targetName;

        if (targetName.empty())
        {
            warn(L"Usage: /op [player]");
            return;
        }

       	shared_ptr<ServerPlayer> targetPlayer;
        targetPlayer = server->getPlayers()->getPlayer(targetName);
        if (!targetPlayer)
        {
            warn(L"Player not found: " + targetName);
            return;
        }

        if (targetPlayer->isModerator() == 1)
        {
            warn(targetName + L" is already an operator !");
            return;
        }

        info(targetName + L" is now an operator.");

        targetPlayer->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_Op, 1);
    }
    else if (cmd == L"deop")
    {
        if (!app.GetGameHostOption(eGameHostOption_CheatsEnabled))
        {
            warn(L"Cheats are not enabled on this server.");
            return;
        }

        if (!player->hasPermission(eGameCommand_Give))
        {
            warn(L"You do not have permission to use this command.");
            return;
        }

        std::wstring targetName;
        ss >> targetName;

        if (targetName.empty())
        {
            warn(L"Usage: /deop [player]");
            return;
        }

       	shared_ptr<ServerPlayer> targetPlayer;
        targetPlayer = server->getPlayers()->getPlayer(targetName);
        if (!targetPlayer)
        {
            warn(L"Player not found: " + targetName);
            return;
        }

        if (targetPlayer->isModerator() != 1)
        {
            warn(targetName + L" is not an operator !");
            return;
        }

        info(targetName + L" has been deopped.");
        targetPlayer->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_Op, 0);
    }
    else
    {
        warn(L"The command '" + cmd + L"' is not recognized. Check the syntax and try again.");
    }
}

void PlayerConnection::handleAnimate(shared_ptr<AnimatePacket> packet)
{
	player->resetLastActionTime();
	if (packet->action == AnimatePacket::SWING)
	{
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
		if (lastLeftClickTick != tickCount)
		{
			int useItemInHand = 1;
			auto item = player->inventory->getSelected();
			int iId = item ? item->id : 0;
			int iCount = item ? item->count : 0;
			int iAux = item ? item->getAuxValue() : 0;
			bool cancelled = FourKitBridge::FirePlayerInteract(
				player->entityId, 0,
				iId, iCount, iAux,
				0, 0, 0, 6, player->dimension,
				&useItemInHand);
			if (cancelled)
				return;
		}
#endif
		player->swing();
	}
}

void PlayerConnection::handlePlayerCommand(shared_ptr<PlayerCommandPacket> packet)
{
	player->resetLastActionTime();
	if (packet->action == PlayerCommandPacket::START_SNEAKING)
	{
		player->setSneaking(true);
	}
	else if (packet->action == PlayerCommandPacket::STOP_SNEAKING)
	{
		player->setSneaking(false);
	}
	else if (packet->action == PlayerCommandPacket::START_FALL_FLYING)
	{
		shared_ptr<ItemInstance> chestItem = player->inventory->armor[LivingEntity::SLOT_CHEST - 1];
		if (!player->isElytraFlying() && !player->isInWater() && chestItem != nullptr
			&& dynamic_cast<ElytraItem*>(chestItem->getItem()) != nullptr && ElytraItem::isFlyEnabled(chestItem))
		{
			player->setElytraFlying(true);
		}
	}
	else if (packet->action == PlayerCommandPacket::STOP_FALL_FLYING)
	{
		if (player->isElytraFlying())
			player->setElytraFlying(false);
	}
	else if (packet->action == PlayerCommandPacket::START_SPRINTING)
	{
		player->setSprinting(true);
	}
	else if (packet->action == PlayerCommandPacket::STOP_SPRINTING)
	{
		player->setSprinting(false);
	}
	else if (packet->action == PlayerCommandPacket::STOP_SLEEPING)
	{
		player->stopSleepInBed(false, true, true);
		synched = false;
	}
	else if (packet->action == PlayerCommandPacket::RIDING_JUMP)
	{
		// currently only supported by horses...
		if ( (player->riding != nullptr) && player->riding->GetType() == eTYPE_HORSE)
		{
			dynamic_pointer_cast<EntityHorse>(player->riding)->onPlayerJump(packet->data);
		}
	}
	else if (packet->action == PlayerCommandPacket::OPEN_INVENTORY)
	{
		// also only supported by horses...
		if ( (player->riding != nullptr) && player->riding->instanceof(eTYPE_HORSE) )
		{
			dynamic_pointer_cast<EntityHorse>(player->riding)->openInventory(player);
		}
	}
	else if (packet->action == PlayerCommandPacket::START_IDLEANIM)
	{
		player->setIsIdle(true);
	}
	else if (packet->action == PlayerCommandPacket::STOP_IDLEANIM)
	{
		player->setIsIdle(false);
	}
}

void PlayerConnection::setShowOnMaps(bool bVal)
{
	player->setShowOnMaps(bVal);
}

void PlayerConnection::handleDisconnect(shared_ptr<DisconnectPacket> packet)
{
	// 4J Stu - Need to remove the player from the receiving list before their socket is NULLed so that we can find another player on their system
	server->getPlayers()->removePlayerFromReceiving( player );
	connection->close(DisconnectPacket::eDisconnect_Quitting);
}

int PlayerConnection::countDelayedPackets()
{
	return connection->countDelayedPackets();
}

void PlayerConnection::info(const wstring& string)
{
	send( shared_ptr<ChatPacket>( new ChatPacket(L"\u00A77" + string) ) );
}

void PlayerConnection::warn(const wstring& string)
{
	send( shared_ptr<ChatPacket>( new ChatPacket(L"\u00A7c" + string) ) );
}

wstring PlayerConnection::getConsoleName()
{
	return player->getName();
}

void PlayerConnection::handleInteract(shared_ptr<InteractPacket> packet)
{
	ServerLevel *level = server->getLevel(player->dimension);
	shared_ptr<Entity> target = level->getEntity(packet->target);
	player->resetLastActionTime();

	// Fix for #8218 - Gameplay: Attacking zombies from a different level often results in no hits being registered
	// 4J Stu - If the client says that we hit something, then agree with it. The canSee can fail here as it checks
	// a ray from head->head, but we may actually be looking at a different part of the entity that can be seen
	// even though the ray is blocked.
	if (target != nullptr)
	{
		// Anti-cheat: enforce reach and LOS on the server to reject forged hits.
		bool canSeeTarget = player->canSee(target);
		double maxDistSq = canSeeTarget ? kInteractReachSq : kInteractBlockedReachSq;
		if (player->distanceToSqr(target) > maxDistSq)
		{
			return;
		}

		if (packet->action == InteractPacket::INTERACT)
		{
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
			{
				int mappedType = FourKitBridge::MapEntityType((int)target->GetType());
				float targetHealth = 0, targetMaxHealth = 0, targetEyeHeight = 0;
				auto living = dynamic_pointer_cast<LivingEntity>(target);
				if (living)
				{
					targetHealth = living->getHealth();
					targetMaxHealth = living->getMaxHealth();
					targetEyeHeight = living->getHeadHeight();
				}
				if (FourKitBridge::FirePlayerInteractEntity(
					player->entityId, target->entityId, mappedType,
					player->dimension, target->x, target->y, target->z,
					targetHealth, targetMaxHealth, targetEyeHeight))
					return;
			}
#endif
			player->interact(target);
		}
		else if (packet->action == InteractPacket::ATTACK)
		{
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
			lastLeftClickTick = tickCount;
#endif
			if ((target->GetType() == eTYPE_ITEMENTITY) || (target->GetType() == eTYPE_EXPERIENCEORB) || (target->GetType() == eTYPE_ARROW) || target == player)
			{
					return;
			}
			player->attack(target);
		}
	}

}

bool PlayerConnection::canHandleAsyncPackets()
{
	return true;
}

void PlayerConnection::handleTexture(shared_ptr<TexturePacket> packet)
{
	// Both PlayerConnection and ClientConnection should handle this mostly the same way

	if(packet->dwBytes==0)
	{
		// Request for texture
#ifndef _CONTENT_PACKAGE
		wprintf(L"Server received request for custom texture %ls\n",packet->textureName.c_str());
#endif
		PBYTE pbData=nullptr;
		DWORD dwBytes=0;
		app.GetMemFileDetails(packet->textureName,&pbData,&dwBytes);

		if(dwBytes!=0)
		{
			send(std::make_shared<TexturePacket>(packet->textureName, pbData, dwBytes));
		}
		else
		{
			m_texturesRequested.push_back( packet->textureName );
		}
	}
	else
	{
		// Response with texture data
#ifndef _CONTENT_PACKAGE
		wprintf(L"Server received custom texture %ls\n",packet->textureName.c_str());
#endif
		app.AddMemoryTextureFile(packet->textureName,packet->pbData,packet->dwBytes);
		server->connection->handleTextureReceived(packet->textureName);
	}
}

void PlayerConnection::handleTextureAndGeometry(shared_ptr<TextureAndGeometryPacket> packet)
{
	// Both PlayerConnection and ClientConnection should handle this mostly the same way

	if(packet->dwTextureBytes==0)
	{
		// Request for texture and geometry
#ifndef _CONTENT_PACKAGE
		wprintf(L"Server received request for custom texture %ls\n",packet->textureName.c_str());
#endif
		PBYTE pbData=nullptr;
		DWORD dwTextureBytes=0;
		app.GetMemFileDetails(packet->textureName,&pbData,&dwTextureBytes);
		DLCSkinFile *pDLCSkinFile = app.m_dlcManager.getSkinFile(packet->textureName);

		if(dwTextureBytes!=0)
		{

			if(pDLCSkinFile)
			{
				if(pDLCSkinFile->getAdditionalBoxesCount()!=0)
				{
					send(std::make_shared<TextureAndGeometryPacket>(packet->textureName, pbData, dwTextureBytes, pDLCSkinFile));
				}
				else
				{
					send(std::make_shared<TextureAndGeometryPacket>(packet->textureName, pbData, dwTextureBytes));
				}
			}
			else
			{
				// we don't have the dlc skin, so retrieve the data from the app store
				vector<SKIN_BOX *> *pvSkinBoxes = app.GetAdditionalSkinBoxes(packet->dwSkinID);
				vector<SKIN_OFFSET *> *pvSkinOffsets = app.GetSkinOffsets(packet->dwSkinID);
				unsigned int uiAnimOverrideBitmask= app.GetAnimOverrideBitmask(packet->dwSkinID);

				send(std::make_shared<TextureAndGeometryPacket>(packet->textureName, pbData, dwTextureBytes, pvSkinBoxes, pvSkinOffsets, uiAnimOverrideBitmask));
			}
		}
		else
		{
			m_texturesRequested.push_back( packet->textureName );
		}
	}
	else
	{
		// Response with texture and geometry data
#ifndef _CONTENT_PACKAGE
		wprintf(L"Server received custom texture %ls and geometry\n",packet->textureName.c_str());
#endif
		app.AddMemoryTextureFile(packet->textureName,packet->pbData,packet->dwTextureBytes);

		// add the geometry to the app list
		if(packet->dwBoxC!=0)
		{
#ifndef _CONTENT_PACKAGE
			wprintf(L"Adding skin boxes for skin id %X, box count %d\n",packet->dwSkinID,packet->dwBoxC);
#endif
			app.SetAdditionalSkinBoxes(packet->dwSkinID,packet->BoxDataA,packet->dwBoxC);
		}// add the offsets to the app list
		if(packet->dwOffsetC!=0)
		{
#ifndef _CONTENT_PACKAGE
			wprintf(L"Adding skin offsets for skin id %X, offset count %d\n",packet->dwSkinID,packet->dwOffsetC);
#endif
			app.SetSkinOffsets(packet->dwSkinID,packet->OffsetDataA,packet->dwOffsetC);
		}
		// Add the anim override
		app.SetAnimOverrideBitmask(packet->dwSkinID,packet->uiAnimOverrideBitmask);

		player->setCustomSkin(packet->dwSkinID);

		server->connection->handleTextureAndGeometryReceived(packet->textureName);
	}
}

void PlayerConnection::handleTextureReceived(const wstring &textureName)
{
	// This sends the server received texture out to any other players waiting for the data
    auto it = find(m_texturesRequested.begin(), m_texturesRequested.end(), textureName);
    if( it != m_texturesRequested.end() )
	{
		PBYTE pbData=nullptr;
		DWORD dwBytes=0;
		app.GetMemFileDetails(textureName,&pbData,&dwBytes);

		if(dwBytes!=0)
		{
			send(std::make_shared<TexturePacket>(textureName, pbData, dwBytes));
			m_texturesRequested.erase(it);
		}
	}
}

void PlayerConnection::handleTextureAndGeometryReceived(const wstring &textureName)
{
	// This sends the server received texture out to any other players waiting for the data
    auto it = find(m_texturesRequested.begin(), m_texturesRequested.end(), textureName);
    if( it != m_texturesRequested.end() )
	{
		PBYTE pbData=nullptr;
		DWORD dwTextureBytes=0;
		app.GetMemFileDetails(textureName,&pbData,&dwTextureBytes);
		DLCSkinFile *pDLCSkinFile=app.m_dlcManager.getSkinFile(textureName);

		if(dwTextureBytes!=0)
		{
			if(pDLCSkinFile && (pDLCSkinFile->getAdditionalBoxesCount()!=0))
			{
				send(std::make_shared<TextureAndGeometryPacket>(textureName, pbData, dwTextureBytes, pDLCSkinFile));
			}
			else
			{
				// get the data from the app
				DWORD dwSkinID = app.getSkinIdFromPath(textureName);
				vector<SKIN_BOX *> *pvSkinBoxes = app.GetAdditionalSkinBoxes(dwSkinID);
				vector<SKIN_OFFSET *> *pvSkinOffsets = app.GetSkinOffsets(dwSkinID);
				unsigned int uiAnimOverrideBitmask= app.GetAnimOverrideBitmask(dwSkinID);

				send(std::make_shared<TextureAndGeometryPacket>(textureName, pbData, dwTextureBytes, pvSkinBoxes, pvSkinOffsets, uiAnimOverrideBitmask));
			}
			m_texturesRequested.erase(it);
		}
	}
}

void PlayerConnection::handleTextureChange(shared_ptr<TextureChangePacket> packet)
{
	switch(packet->action)
	{
	case TextureChangePacket::e_TextureChange_Skin:
		player->setCustomSkin( app.getSkinIdFromPath( packet->path ) );
#ifndef _CONTENT_PACKAGE
		wprintf(L"Skin for server player %ls has changed to %ls (%d)\n", player->name.c_str(), player->customTextureUrl.c_str(), player->getPlayerDefaultSkin() );
#endif
		break;
	case TextureChangePacket::e_TextureChange_Cape:
		player->setCustomCape( Player::getCapeIdFromPath( packet->path ) );
		//player->customTextureUrl2 = packet->path;
#ifndef _CONTENT_PACKAGE
		wprintf(L"Cape for server player %ls has changed to %ls\n", player->name.c_str(), player->customTextureUrl2.c_str() );
#endif
		break;
	}
	if(!packet->path.empty() && packet->path.substr(0,3).compare(L"def") != 0 && !app.IsFileInMemoryTextures(packet->path))
	{
        if (server->connection->addPendingTextureRequest(packet->path))
        {
#ifndef _CONTENT_PACKAGE
            wprintf(L"Sending texture packet to get custom skin %ls from player %ls\n", packet->path.c_str(), player->name.c_str());
#endif
            send(std::make_shared<TexturePacket>(
                packet->path,
                nullptr,
                static_cast<DWORD>(0)
                ));

        }
    }
	else if(!packet->path.empty() && app.IsFileInMemoryTextures(packet->path))
	{
		// Update the ref count on the memory texture data
		app.AddMemoryTextureFile(packet->path,nullptr,0);
	}
	server->getPlayers()->broadcastAll(std::make_shared<TextureChangePacket>(player, packet->action, packet->path), player->dimension );
}

void PlayerConnection::handleTextureAndGeometryChange(shared_ptr<TextureAndGeometryChangePacket> packet)
{

	player->setCustomSkin( app.getSkinIdFromPath( packet->path ) );
#ifndef _CONTENT_PACKAGE
	wprintf(L"PlayerConnection::handleTextureAndGeometryChange - Skin for server player %ls has changed to %ls (%d)\n", player->name.c_str(), player->customTextureUrl.c_str(), player->getPlayerDefaultSkin() );
#endif


	if(!packet->path.empty() && packet->path.substr(0,3).compare(L"def") != 0 && !app.IsFileInMemoryTextures(packet->path))
	{
		if(	server->connection->addPendingTextureRequest(packet->path))
		{
#ifndef _CONTENT_PACKAGE
			wprintf(L"Sending texture packet to get custom skin %ls from player %ls\n",packet->path.c_str(), player->name.c_str());
#endif
            send(std::make_shared<TextureAndGeometryPacket>(
                packet->path,
                nullptr,
                static_cast<DWORD>(0)));
		}
	}
	else if(!packet->path.empty() && app.IsFileInMemoryTextures(packet->path))
	{
		// Update the ref count on the memory texture data
		app.AddMemoryTextureFile(packet->path,nullptr,0);

		player->setCustomSkin(packet->dwSkinID);

		// If we already have the texture, then we already have the model parts too
		//app.SetAdditionalSkinBoxes(packet->dwSkinID,)
		//DebugBreak();
	}
	server->getPlayers()->broadcastAll(std::make_shared<TextureAndGeometryChangePacket>(player, packet->path), player->dimension );
}

void PlayerConnection::handleServerSettingsChanged(shared_ptr<ServerSettingsChangedPacket> packet)
{
	if(packet->action==ServerSettingsChangedPacket::HOST_IN_GAME_SETTINGS)
	{
		INetworkPlayer *networkPlayer = getNetworkPlayer();
		bool isHost = (networkPlayer != nullptr && networkPlayer->IsHost());
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
		// On dedicated servers, only the host can change server settings.
		// Moderators (OPs) should not be able to alter game rules.
		if (!isHost)
		{
			app.DebugPrintf("SECURITY: Non-host player %ls attempted to change server settings\n",
				player->getName().c_str());
			return;
		}
#endif
		if( isHost || player->isModerator())
		{
			app.SetGameHostOption(eGameHostOption_FireSpreads, app.GetGameHostOption(packet->data,eGameHostOption_FireSpreads));
			app.SetGameHostOption(eGameHostOption_TNT, app.GetGameHostOption(packet->data,eGameHostOption_TNT));
			app.SetGameHostOption(eGameHostOption_MobGriefing, app.GetGameHostOption(packet->data, eGameHostOption_MobGriefing));
			app.SetGameHostOption(eGameHostOption_KeepInventory, app.GetGameHostOption(packet->data, eGameHostOption_KeepInventory));
			app.SetGameHostOption(eGameHostOption_DoMobSpawning, app.GetGameHostOption(packet->data, eGameHostOption_DoMobSpawning));
			app.SetGameHostOption(eGameHostOption_DoMobLoot, app.GetGameHostOption(packet->data, eGameHostOption_DoMobLoot));
			app.SetGameHostOption(eGameHostOption_DoTileDrops, app.GetGameHostOption(packet->data, eGameHostOption_DoTileDrops));
			app.SetGameHostOption(eGameHostOption_DoDaylightCycle, app.GetGameHostOption(packet->data, eGameHostOption_DoDaylightCycle));
			app.SetGameHostOption(eGameHostOption_NaturalRegeneration, app.GetGameHostOption(packet->data, eGameHostOption_NaturalRegeneration));
			app.SetGameHostOption(eGameHostOption_DoWeatherCycle, app.GetGameHostOption(packet->data, eGameHostOption_DoWeatherCycle));

			server->getPlayers()->broadcastAll(std::make_shared<ServerSettingsChangedPacket>(ServerSettingsChangedPacket::HOST_IN_GAME_SETTINGS, app.GetGameHostOption(eGameHostOption_All)));

			// Update the QoS data
			g_NetworkManager.UpdateAndSetGameSessionData();
		}
	}
}

void PlayerConnection::handleKickPlayer(shared_ptr<KickPlayerPacket> packet)
{
	INetworkPlayer *networkPlayer = getNetworkPlayer();
	bool isHost = (networkPlayer != nullptr && networkPlayer->IsHost());
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
	// Live ops.json check for non-host players
	if (!isHost)
	{
		PlayerUID kickerXuid = m_offlineXUID;
		if (kickerXuid == INVALID_XUID) kickerXuid = m_onlineXUID;
		if (!ServerRuntime::Access::IsPlayerOp(kickerXuid))
		{
			app.DebugPrintf("SECURITY: Non-OP player %ls attempted to kick\n", player->getName().c_str());
			{
				INetworkPlayer *npLog = getNetworkPlayer();
				if (npLog != nullptr)
					ServerRuntime::ServerLogManager::OnUnauthorizedCommand(npLog->GetSmallId(), player->getName(), "kick");
			}
			return;
		}
	}
#endif
	if( isHost || player->isModerator())
	{
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
		// On dedicated servers, non-host moderators cannot kick other moderators or the host.
		if (!isHost)
		{
			for (auto &checkingPlayer : server->getPlayers()->players)
			{
				if (checkingPlayer != nullptr &&
					checkingPlayer->connection->getNetworkPlayer() != nullptr &&
					checkingPlayer->connection->getNetworkPlayer()->GetSmallId() == packet->m_networkSmallId)
				{
					if (checkingPlayer->isModerator() ||
						checkingPlayer->connection->getNetworkPlayer()->IsHost())
					{
						app.DebugPrintf("SECURITY: Moderator %ls tried to kick host/moderator %ls\n",
							player->getName().c_str(), checkingPlayer->getName().c_str());
						return;
					}
					break;
				}
			}
		}
		app.DebugPrintf("CMD: Player %ls kicked player with smallId=%d\n",
			player->getName().c_str(), packet->m_networkSmallId);
#endif
		server->getPlayers()->kickPlayerByShortId(packet->m_networkSmallId);
	}
}

void PlayerConnection::handleGameCommand(shared_ptr<GameCommandPacket> packet)
{
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
	INetworkPlayer *networkPlayer = getNetworkPlayer();
	bool isHost = (networkPlayer != nullptr && networkPlayer->IsHost());
	if (!isHost)
	{
		// Live ops.json check - in-memory isModerator() can be stale if ops.json was edited mid-session
		PlayerUID cmdXuid = m_offlineXUID;
		if (cmdXuid == INVALID_XUID) cmdXuid = m_onlineXUID;
		if (!ServerRuntime::Access::IsPlayerOp(cmdXuid))
		{
			app.DebugPrintf("SECURITY: Non-OP player %ls attempted server command id=%d\n",
				player->getName().c_str(), static_cast<int>(packet->command));
			{
				INetworkPlayer *npLog = getNetworkPlayer();
				if (npLog != nullptr)
					ServerRuntime::ServerLogManager::OnUnauthorizedCommand(npLog->GetSmallId(), player->getName(), "game-command");
			}
			return;
		}
	}
	app.DebugPrintf("CMD: Player %ls (OP=%d, Host=%d) executed command id=%d\n",
		player->getName().c_str(), player->isModerator() ? 1 : 0, isHost ? 1 : 0,
		static_cast<int>(packet->command));
#endif


	MinecraftServer::getInstance()->getCommandDispatcher()->performCommand(player, packet->command, packet->data);
}

void PlayerConnection::handleClientCommand(shared_ptr<ClientCommandPacket> packet)
{
	player->resetLastActionTime();
	if (packet->action == ClientCommandPacket::PERFORM_RESPAWN)
	{
		if (player->wonGame)
		{
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
			int oldEntityId = player->entityId;
#endif
			player = server->getPlayers()->respawn(player, player->m_enteredEndExitPortal?0:player->dimension, true);
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
			FourKitBridge::UpdatePlayerEntityId(oldEntityId, player->entityId);
#endif
		}
		else if (player->level->getLevelData()->isHardcore())
		{
			// Hardcore mode — server rejects respawn. Ban and disconnect are already
			// handled in ServerPlayer::die() via banPlayerForHardcoreDeath().
			return;
		}
		else
		{
			if (player->getHealth() > 0) return;
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
			int oldEntityId = player->entityId;
#endif
			player = server->getPlayers()->respawn(player, 0, false);
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
			FourKitBridge::UpdatePlayerEntityId(oldEntityId, player->entityId);
#endif
		}
	}
}

void PlayerConnection::handleRespawn(shared_ptr<RespawnPacket> packet)
{
}

void PlayerConnection::handleContainerClose(shared_ptr<ContainerClosePacket> packet)
{
	player->doCloseContainer();
}

#ifndef _CONTENT_PACKAGE
void PlayerConnection::handleContainerSetSlot(shared_ptr<ContainerSetSlotPacket> packet)
{
	if(player->gameMode->isSurvival()){ // Still allow creative players to change slots manually with packets(?) -- might want this different.
		server->warn(L"Player " + player->getName() + L" just tried to set a slot in a container in survival mode");
		return;
	}
	if (packet->containerId == AbstractContainerMenu::CONTAINER_ID_CARRIED )
	{
		player->inventory->setCarried(packet->item);
	}
	else
	{
		if (packet->containerId == AbstractContainerMenu::CONTAINER_ID_INVENTORY && packet->slot >= 36 && packet->slot < 36 + 9)
		{
			shared_ptr<ItemInstance> lastItem = player->inventoryMenu->getSlot(packet->slot)->getItem();
			if (packet->item != nullptr)
			{
				if (lastItem == nullptr || lastItem->count < packet->item->count)
				{
					packet->item->popTime = Inventory::POP_TIME_DURATION;
				}
			}
			player->inventoryMenu->setItem(packet->slot, packet->item);
			player->ignoreSlotUpdateHack = true;
			player->containerMenu->broadcastChanges();
			player->broadcastCarriedItem();
			player->ignoreSlotUpdateHack = false;
		}
		else if (packet->containerId == player->containerMenu->containerId)
		{
			player->containerMenu->setItem(packet->slot, packet->item);
			player->ignoreSlotUpdateHack = true;
			player->containerMenu->broadcastChanges();
			player->broadcastCarriedItem();
			player->ignoreSlotUpdateHack = false;
		}
	}
}
#endif

void PlayerConnection::handleContainerClick(shared_ptr<ContainerClickPacket> packet)
{
	player->resetLastActionTime();
	if (player->containerMenu->containerId == packet->containerId && player->containerMenu->isSynched(player))
	{
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
		int fourKitClickResult = FourKitBridge::FireInventoryClick(player->entityId, packet->slotNum, packet->buttonNum, packet->clickType);
		if (fourKitClickResult == 1)
		{
			expectedAcks[player->containerMenu->containerId] = packet->uid;
			player->connection->send(std::make_shared<ContainerAckPacket>(packet->containerId, packet->uid, false));
			player->containerMenu->setSynched(player, false);
			vector<shared_ptr<ItemInstance>> items;
			for (unsigned int i = 0; i < player->containerMenu->slots.size(); i++)
				items.push_back(player->containerMenu->slots.at(i)->getItem());
			player->refreshContainer(player->containerMenu, &items);
			return;
		}
#endif
		shared_ptr<ItemInstance> clicked = player->containerMenu->clicked(packet->slotNum, packet->buttonNum, packet->clickType, player);

		if (ItemInstance::matches(packet->item, clicked))
		{
			// Yep, you sure did click what you claimed to click!
			player->connection->send(std::make_shared<ContainerAckPacket>(packet->containerId, packet->uid, true));
			player->ignoreSlotUpdateHack = true;
			player->containerMenu->broadcastChanges();
			player->broadcastCarriedItem();
			player->ignoreSlotUpdateHack = false;
		}
		else
		{
			// No, you clicked the wrong thing!
			expectedAcks[player->containerMenu->containerId] = packet->uid;
			player->connection->send(std::make_shared<ContainerAckPacket>(packet->containerId, packet->uid, false));
			player->containerMenu->setSynched(player, false);

			vector<shared_ptr<ItemInstance> > items;
			for (unsigned int i = 0; i < player->containerMenu->slots.size(); i++)
			{
				items.push_back(player->containerMenu->slots.at(i)->getItem());
			}
			player->refreshContainer(player->containerMenu, &items);

			//                player.containerMenu.broadcastChanges();
		}
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
		if (fourKitClickResult == 2)
		{
			vector<shared_ptr<ItemInstance>> refreshItems;
			for (unsigned int i = 0; i < player->containerMenu->slots.size(); i++)
				refreshItems.push_back(player->containerMenu->slots.at(i)->getItem());
			player->refreshContainer(player->containerMenu, &refreshItems);
		}
#endif
	}

}

void PlayerConnection::handleContainerButtonClick(shared_ptr<ContainerButtonClickPacket> packet)
{
	player->resetLastActionTime();
	if (player->containerMenu->containerId == packet->containerId && player->containerMenu->isSynched(player))
	{
		player->containerMenu->clickMenuButton(player, packet->buttonId);
		player->containerMenu->broadcastChanges();
	}
}

void PlayerConnection::handleSetCreativeModeSlot(shared_ptr<SetCreativeModeSlotPacket> packet)
{
	if (player->gameMode->isCreative())
	{
		bool drop = packet->slotNum < 0;
		shared_ptr<ItemInstance> item = packet->item;

		if(item != nullptr && item->id == Item::map_Id)
		{
			int mapScale = 3;
#ifdef _LARGE_WORLDS
			int scale = MapItemSavedData::MAP_SIZE * 2 * (1 << mapScale);
			int centreXC = static_cast<int>(Math::round(player->x / scale) * scale);
			int centreZC = static_cast<int>(Math::round(player->z / scale) * scale);
#else
			// 4J-PB - for Xbox maps, we'll centre them on the origin of the world, since we can fit the whole world in our map
			int centreXC = 0;
			int centreZC = 0;
#endif
			item->setAuxValue( player->level->getAuxValueForMap(player->getXuid(), player->dimension, centreXC, centreZC, mapScale) );

			shared_ptr<MapItemSavedData> data = MapItem::getSavedData(item->getAuxValue(), player->level);
			// 4J Stu - We only have one map per player per dimension, so don't reset the one that they have
			// when a new one is created
			wchar_t buf[64];
			swprintf(buf,64,L"map_%d", item->getAuxValue());
			std::wstring id = wstring(buf);
			if( data == nullptr )
			{
				data = std::make_shared<MapItemSavedData>(id);
			}
			player->level->setSavedData(id, (shared_ptr<SavedData> ) data);

			data->scale = mapScale;
			// 4J-PB - for Xbox maps, we'll centre them on the origin of the world, since we can fit the whole world in our map
			data->x = centreXC;
			data->z = centreZC;
			data->dimension = static_cast<byte>(player->level->dimension->id);
			data->setDirty();
		}

		bool validSlot = (packet->slotNum >= InventoryMenu::CRAFT_SLOT_START && packet->slotNum < (InventoryMenu::USE_ROW_SLOT_START + Inventory::getSelectionSize()));
		bool validItem = item == nullptr || (item->id < Item::items.length && item->id >= 0 && Item::items[item->id] != nullptr);
		bool validData = item == nullptr || (item->getAuxValue() >= 0 && item->count > 0 && item->count <= 64);

		if (validSlot && validItem && validData)
		{
			if (item == nullptr)
			{
				player->inventoryMenu->setItem(packet->slotNum, nullptr);
			}
			else
			{
				player->inventoryMenu->setItem(packet->slotNum, item );
			}
			player->inventoryMenu->setSynched(player, true);
			//                player.slotChanged(player.inventoryMenu, packet.slotNum, player.inventoryMenu.getSlot(packet.slotNum).getItem());
		}
		else if (drop && validItem && validData)
		{
			if (dropSpamTickCount < SharedConstants::TICKS_PER_SECOND * 10)
			{
				dropSpamTickCount += SharedConstants::TICKS_PER_SECOND;
				// drop item
				shared_ptr<ItemEntity> dropped = player->drop(item);
				if (dropped != nullptr)
				{
					dropped->setShortLifeTime();
				}
			}
		}

		if( item != nullptr && item->id == Item::map_Id )
		{
			// 4J Stu - Maps need to have their aux value update, so the client should always be assumed to be wrong
			// This is how the Java works, as the client also incorrectly predicts the auxvalue of the mapItem
			vector<shared_ptr<ItemInstance> > items;
			for (unsigned int i = 0; i < player->inventoryMenu->slots.size(); i++)
			{
				items.push_back(player->inventoryMenu->slots.at(i)->getItem());
			}
			player->refreshContainer(player->inventoryMenu, &items);
		}
	}
}

void PlayerConnection::handleContainerAck(shared_ptr<ContainerAckPacket> packet)
{
    auto it = expectedAcks.find(player->containerMenu->containerId);

    if (it != expectedAcks.end() && packet->uid == it->second && player->containerMenu->containerId == packet->containerId && !player->containerMenu->isSynched(player))
	{
		player->containerMenu->setSynched(player, true);
	}
}

void PlayerConnection::handleSignUpdate(shared_ptr<SignUpdatePacket> packet)
{
	player->resetLastActionTime();
	app.DebugPrintf("PlayerConnection::handleSignUpdate\n");

	ServerLevel *level = server->getLevel(player->dimension);
	if (level->hasChunkAt(packet->x, packet->y, packet->z))
	{
		shared_ptr<TileEntity> te = level->getTileEntity(packet->x, packet->y, packet->z);

		if (dynamic_pointer_cast<SignTileEntity>(te) != nullptr)
		{
			shared_ptr<SignTileEntity> ste = dynamic_pointer_cast<SignTileEntity>(te);
			if (!ste->isEditable() || ste->getPlayerWhoMayEdit() != player)
			{
				server->warn(L"Player " + player->getName() + L" just tried to change non-editable sign");
				return;
			}
		}

		// 4J-JEV: Changed to allow characters to display as a [].
		if (dynamic_pointer_cast<SignTileEntity>(te) != nullptr)
		{
			int x = packet->x;
			int y = packet->y;
			int z = packet->z;
			shared_ptr<SignTileEntity> ste = dynamic_pointer_cast<SignTileEntity>(te);

			wstring lines[4];
			for (int i = 0; i < 4; i++)
			{
				lines[i] = packet->lines[i].substr(0,15);
			}

#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
			{
				std::wstring outLines[4];
				bool cancelled = FourKitBridge::FireSignChange(
					player->entityId, player->dimension,
					x, y, z,
					lines[0], lines[1], lines[2], lines[3],
					outLines);
				if (cancelled)
					return;
				for (int i = 0; i < 4; i++)
					lines[i] = outLines[i];
			}
#endif

			for (int i = 0; i < 4; i++)
			{
				ste->SetMessage( i, lines[i] );
			}
			ste->SetVerified(false);
			ste->setChanged();
			level->sendTileUpdated(x, y, z);
		}
	}

}

void PlayerConnection::handleKeepAlive(shared_ptr<KeepAlivePacket> packet)
{
	if (packet->id == lastKeepAliveId && lastKeepAliveTime != 0)
	{
		int time = static_cast<int>(System::nanoTime() / 1000000 - lastKeepAliveTime);
		player->latency = (player->latency * 3 + time) / 4;
	}
}

void PlayerConnection::handlePlayerInfo(shared_ptr<PlayerInfoPacket> packet)
{
	INetworkPlayer *networkPlayer = getNetworkPlayer();
	bool isHost = (networkPlayer != nullptr && networkPlayer->IsHost());
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
	// Live ops.json check for non-host players
	if (!isHost)
	{
		PlayerUID infoXuid = m_offlineXUID;
		if (infoXuid == INVALID_XUID) infoXuid = m_onlineXUID;
		if (!ServerRuntime::Access::IsPlayerOp(infoXuid))
		{
			return;
		}
	}
#endif
	if( isHost || player->isModerator() )
	{
		shared_ptr<ServerPlayer> serverPlayer;
		// Find the player being edited
		for(auto& checkingPlayer : server->getPlayers()->players)
		{
			if(checkingPlayer->connection->getNetworkPlayer() != nullptr && checkingPlayer->connection->getNetworkPlayer()->GetSmallId() == packet->m_networkSmallId)
			{
				serverPlayer = checkingPlayer;
				break;
			}
		}

		if(serverPlayer != nullptr)
		{
			unsigned int origPrivs = serverPlayer->getAllPlayerGamePrivileges();

			bool trustPlayers = app.GetGameHostOption(eGameHostOption_TrustPlayers) != 0;
			bool cheats = app.GetGameHostOption(eGameHostOption_CheatsEnabled) != 0;
			if(serverPlayer == player)
			{
				GameType *gameType = GameType::SURVIVAL;
				if (Player::getPlayerGamePrivilege(packet->m_playerPrivileges,Player::ePlayerGamePrivilege_AdventureMode)) gameType = GameType::ADVENTURE;
				else if (Player::getPlayerGamePrivilege(packet->m_playerPrivileges,Player::ePlayerGamePrivilege_CreativeMode)) gameType = GameType::CREATIVE;
				gameType = LevelSettings::validateGameType(gameType->getId());
				if (serverPlayer->gameMode->getGameModeForPlayer() != gameType)
				{
#ifndef _CONTENT_PACKAGE
					wprintf(L"Setting %ls to game mode %d\n", serverPlayer->name.c_str(), gameType->getId());
#endif
					serverPlayer->setGameMode(gameType);
				}
				else
				{
#ifndef _CONTENT_PACKAGE
					wprintf(L"%ls already has game mode %d\n", serverPlayer->name.c_str(), gameType);
#endif
				}
				if(cheats)
				{
					// Editing self
					bool canBeInvisible = Player::getPlayerGamePrivilege(origPrivs, Player::ePlayerGamePrivilege_CanToggleInvisible) != 0;
					if(canBeInvisible)serverPlayer->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_Invisible,Player::getPlayerGamePrivilege(packet->m_playerPrivileges,Player::ePlayerGamePrivilege_Invisible) );
					if(canBeInvisible)serverPlayer->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_Invulnerable,Player::getPlayerGamePrivilege(packet->m_playerPrivileges,Player::ePlayerGamePrivilege_Invulnerable) );

					bool inCreativeMode = Player::getPlayerGamePrivilege(origPrivs,Player::ePlayerGamePrivilege_CreativeMode) != 0;
					if(!inCreativeMode)
					{
						bool canFly = Player::getPlayerGamePrivilege(origPrivs,Player::ePlayerGamePrivilege_CanToggleFly);
						bool canChangeHunger = Player::getPlayerGamePrivilege(origPrivs,Player::ePlayerGamePrivilege_CanToggleClassicHunger);

						if(canFly)serverPlayer->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_CanFly,Player::getPlayerGamePrivilege(packet->m_playerPrivileges,Player::ePlayerGamePrivilege_CanFly) );
						if(canChangeHunger)serverPlayer->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_ClassicHunger,Player::getPlayerGamePrivilege(packet->m_playerPrivileges,Player::ePlayerGamePrivilege_ClassicHunger) );
					}
				}
			}
			else
			{
				// Editing someone else
				if(!trustPlayers && !serverPlayer->connection->getNetworkPlayer()->IsHost())
				{
					serverPlayer->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_CannotMine,Player::getPlayerGamePrivilege(packet->m_playerPrivileges,Player::ePlayerGamePrivilege_CannotMine) );
					serverPlayer->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_CannotBuild,Player::getPlayerGamePrivilege(packet->m_playerPrivileges,Player::ePlayerGamePrivilege_CannotBuild) );
					serverPlayer->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_CannotAttackPlayers,Player::getPlayerGamePrivilege(packet->m_playerPrivileges,Player::ePlayerGamePrivilege_CannotAttackPlayers) );
					serverPlayer->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_CannotAttackAnimals,Player::getPlayerGamePrivilege(packet->m_playerPrivileges,Player::ePlayerGamePrivilege_CannotAttackAnimals) );
					serverPlayer->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_CanUseDoorsAndSwitches,Player::getPlayerGamePrivilege(packet->m_playerPrivileges,Player::ePlayerGamePrivilege_CanUseDoorsAndSwitches) );
					serverPlayer->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_CanUseContainers,Player::getPlayerGamePrivilege(packet->m_playerPrivileges,Player::ePlayerGamePrivilege_CanUseContainers) );
				}

				if(networkPlayer->IsHost())
				{
					if(cheats)
					{
						serverPlayer->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_CanToggleInvisible,Player::getPlayerGamePrivilege(packet->m_playerPrivileges,Player::ePlayerGamePrivilege_CanToggleInvisible) );
						serverPlayer->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_CanToggleFly,Player::getPlayerGamePrivilege(packet->m_playerPrivileges,Player::ePlayerGamePrivilege_CanToggleFly) );
						serverPlayer->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_CanToggleClassicHunger,Player::getPlayerGamePrivilege(packet->m_playerPrivileges,Player::ePlayerGamePrivilege_CanToggleClassicHunger) );
						serverPlayer->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_CanTeleport,Player::getPlayerGamePrivilege(packet->m_playerPrivileges,Player::ePlayerGamePrivilege_CanTeleport) );
					}
#if defined(_WINDOWS64) && defined(MINECRAFT_SERVER_BUILD)
					// On dedicated servers, OP can only be granted/revoked if the target is in ops.json.
					// This prevents runtime OP escalation via crafted PlayerInfoPackets.
					bool wantsOp = Player::getPlayerGamePrivilege(packet->m_playerPrivileges, Player::ePlayerGamePrivilege_Op) != 0;
					PlayerUID targetXuid = serverPlayer->connection->m_offlineXUID;
					if (targetXuid == INVALID_XUID) targetXuid = serverPlayer->connection->m_onlineXUID;
					if (wantsOp && !ServerRuntime::Access::IsPlayerOp(targetXuid))
					{
						app.DebugPrintf("SECURITY: Host tried to OP player %ls who is not in ops.json\n",
							serverPlayer->getName().c_str());
					}
					else
					{
						serverPlayer->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_Op, wantsOp ? 1u : 0u);
					}
#else
					serverPlayer->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_Op,Player::getPlayerGamePrivilege(packet->m_playerPrivileges,Player::ePlayerGamePrivilege_Op) );
#endif
				}
			}

			server->getPlayers()->broadcastAll(std::make_shared<PlayerInfoPacket>(serverPlayer));
		}
	}
}

bool PlayerConnection::isServerPacketListener()
{
	return true;
}

void PlayerConnection::handlePlayerAbilities(shared_ptr<PlayerAbilitiesPacket> playerAbilitiesPacket)
{
	player->abilities.flying = playerAbilitiesPacket->isFlying() && player->abilities.mayfly;
}

//void handleChatAutoComplete(ChatAutoCompletePacket packet) {
//	StringBuilder result = new StringBuilder();

//	for (String candidate : server.getAutoCompletions(player, packet.getMessage())) {
//		if (result.length() > 0) result.append("\0");

//		result.append(candidate);
//	}

//	player.connection.send(new ChatAutoCompletePacket(result.toString()));
//}

//void handleClientInformation(shared_ptr<ClientInformationPacket> packet)
//{
//	player->updateOptions(packet);
//}

static bool isValidBookTag(CompoundTag *tag)
{
	if (tag == nullptr) return false;
	if (tag->contains(L"title") && tag->getString(L"title").length() > 16) return false;
	if (tag->contains(L"author") && tag->getString(L"author").length() > 32) return false;
	if (tag->contains(L"pages"))
	{
		ListTag<StringTag> *pages = (ListTag<StringTag> *) tag->getList(L"pages");
		if (pages == nullptr) return false;
		if (pages->size() > 50) return false;
		for (int i = 0; i < pages->size(); i++)
		{
			if (pages->get(i) == nullptr || pages->get(i)->data.length() > 1024) return false;
		}
	}
	return true;
}

void PlayerConnection::handleCustomPayload(shared_ptr<CustomPayloadPacket> customPayloadPacket)
{
	if (CustomPayloadPacket::CUSTOM_BOOK_PACKET.compare(customPayloadPacket->identifier) == 0)
	{
		ByteArrayInputStream bais(customPayloadPacket->data);
		DataInputStream input(&bais);
		shared_ptr<ItemInstance> sentItem = Packet::readItem(&input);

		if (sentItem == nullptr || !isValidBookTag(sentItem->tag)) return;

		// make sure the sent item is the currently carried item
		shared_ptr<ItemInstance> carried = player->inventory->getSelected();
		if (carried != nullptr && sentItem->id == Item::writable_book_Id && sentItem->id == carried->id)
		{
			player->inventory->setItem(player->inventory->selected, sentItem);
		}
	}
	else if (CustomPayloadPacket::CUSTOM_BOOK_SIGN_PACKET.compare(customPayloadPacket->identifier) == 0)
	{
		ByteArrayInputStream bais(customPayloadPacket->data);
		DataInputStream input(&bais);
		shared_ptr<ItemInstance> sentItem = Packet::readItem(&input);

		if (sentItem == nullptr || !isValidBookTag(sentItem->tag)) return;

		// make sure the sent item is the currently carried item
		shared_ptr<ItemInstance> carried = player->inventory->getSelected();

		if (carried != nullptr && sentItem->id == Item::writable_book_Id && sentItem->id == carried->id)
		{
			sentItem->setHoverName(sentItem->tag->getString(L"title"));
			sentItem->id = 387;
			player->inventory->setItem(player->inventory->selected, sentItem);
		}
	}
	/*else if (CustomPayloadPacket::QUICK_EQUIP_PACKET.compare(customPayloadPacket->identifier) == 0) {
		//ByteArrayInputStream bais(customPayloadPacket->data);
		//DataInputStream input(&bais);
		//shared_ptr<ItemInstance> sentItem = Packet::readItem(&input);
		////->connection->send(std::make_shared<SetEquippedItemPacket>(e->entityId, i, item));
		//int slot = Mob::getEquipmentSlotForItem(sentItem) - 1;

		//// If player is in survival mode (not creative)
		//if(!player->abilities.instabuild) { //
		//	// Equip the armor to the appropriate slot
		//	if (player->inventory->armor[slot] == nullptr) {
		//		player->inventory->setItem(36 + slot, sentItem);
		//		player->inventory->removeItemNoUpdate(player->inventory->selected);
		//	}
		//	else {
		//		player->inventory->setItem(player->inventory->selected, player->inventory->armor[slot]);
		//		player->inventory->setItem(36 + slot, sentItem);
		//	}
		//}
		//else {
		//	if (player->inventory->armor[slot] == nullptr) {
		//		player->inventory->setItem(36 + slot, sentItem);
		//	}
		//	else {
		//		player->inventory->setItem(player->inventory->selected, player->inventory->armor[slot]);
		//		player->inventory->setItem(36 + slot, sentItem);
		//	}
		//}
		//PlayerList* playerList = MinecraftServer::getInstance()->getPlayers();
		//playerList->broadcastAll(std::make_shared<SetEquippedItemPacket>(player->entityId, slot, sentItem));

	}*/
	else if (CustomPayloadPacket::TRADER_SELECTION_PACKET.compare(customPayloadPacket->identifier) == 0)
	{
		ByteArrayInputStream bais(customPayloadPacket->data);
		DataInputStream input(&bais);
		int selection = input.readInt();

		AbstractContainerMenu *menu = player->containerMenu;
		if (dynamic_cast<MerchantMenu *>(menu))
		{
			static_cast<MerchantMenu *>(menu)->setSelectionHint(selection);
		}
	}
	else if (CustomPayloadPacket::SET_ADVENTURE_COMMAND_PACKET.compare(customPayloadPacket->identifier) == 0)
	{
		if (!server->isCommandBlockEnabled())
		{
			app.DebugPrintf("Command blocks not enabled");
			//player->sendMessage(ChatMessageComponent.forTranslation("advMode.notEnabled"));
		}
		else if (player->hasPermission(eGameCommand_Effect) && player->abilities.instabuild)
		{
			ByteArrayInputStream bais(customPayloadPacket->data);
			DataInputStream input(&bais);
			int x = input.readInt();
			int y = input.readInt();
			int z = input.readInt();
			wstring command = Packet::readUtf(&input, 256);

			shared_ptr<TileEntity> tileEntity = player->level->getTileEntity(x, y, z);
			shared_ptr<CommandBlockEntity> cbe = dynamic_pointer_cast<CommandBlockEntity>(tileEntity);
			if (tileEntity != nullptr && cbe != nullptr)
			{
				cbe->setCommand(command);
				player->level->sendTileUpdated(x, y, z);
				//player->sendMessage(ChatMessageComponent.forTranslation("advMode.setCommand.success", command));
			}
		}
		else
		{
			//player.sendMessage(ChatMessageComponent.forTranslation("advMode.notAllowed"));
		}
	}
	else if (CustomPayloadPacket::SET_BEACON_PACKET.compare(customPayloadPacket->identifier) == 0)
	{
	    if (dynamic_cast<BeaconMenu *>(player->containerMenu) != nullptr)
	    {
	        ByteArrayInputStream bais(customPayloadPacket->data);
	        DataInputStream input(&bais);
	        int primary = input.readInt();
	        int secondary = input.readInt();

	        BeaconMenu *beaconMenu = static_cast<BeaconMenu *>(player->containerMenu);
	        Slot *slot = beaconMenu->getSlot(0);

	        if (slot != nullptr && slot->hasItem())
	        {
	            shared_ptr<BeaconTileEntity> beacon = beaconMenu->getBeacon();

	            int prevPrimary = beacon->getPrimaryPower();
	            int prevSecondary = beacon->getSecondaryPower();

	            beacon->setPrimaryPower(primary);
	            beacon->setSecondaryPower(secondary);

	            // Only consume the payment item if the powers actually changed
	            if (beacon->getPrimaryPower() != prevPrimary ||
                    beacon->getSecondaryPower() != prevSecondary)
	            {
	                slot->remove(1);
	            }

	            beacon->setChanged();
	        }
	    }
	}
	else if (CustomPayloadPacket::SET_ITEM_NAME_PACKET.compare(customPayloadPacket->identifier) == 0)
	{
	    AnvilMenu *menu = dynamic_cast<AnvilMenu *>(player->containerMenu);
	    if (menu)
	    {
	        if (customPayloadPacket->data.data == nullptr || customPayloadPacket->data.length < 1)
	        {
	            menu->setItemName(L"");
	        }
	        else
	        {
	            ByteArrayInputStream bais(customPayloadPacket->data);
	            DataInputStream dis(&bais);
	            wstring name = dis.readUTF();

	            if (name.length() <= 30)
	            {
	                menu->setItemName(name);
	            }
	        }
	    }
	}
}

bool PlayerConnection::isDisconnected()
{
	return done;
}

// 4J Added

void PlayerConnection::handleDebugOptions(shared_ptr<DebugOptionsPacket> packet)
{
#ifdef _DEBUG
    // Player player = dynamic_pointer_cast<Player>( player->shared_from_this() );
    player->SetDebugOptions(packet->m_uiVal);
#endif
}



static int countBannerPatternDyes(int patternIndex)
{
	return BannerPatternRecipe::getCraftDyeCount(patternIndex);
}

static bool bannerMatchesPatterns(shared_ptr<ItemInstance> item, short aux, const vector<char>& indexs, const vector<char>& colors)
{
	if (item == nullptr || item->id != Tile::standing_banner_Id) return false;
	if (item->getAuxValue() != aux) return false;
	vector<char> itemIndexs = BannerPatternRecipe::getBannerPatternIndexs(item);
	vector<char> itemColors = BannerPatternRecipe::getBannerColorIndexs(item);
	return itemIndexs == indexs && itemColors == colors;
}

static void removeOneFromSlot(shared_ptr<ServerPlayer> player, int slot)
{
	shared_ptr<ItemInstance>& item = player->inventory->items[slot];
	if (item == nullptr) return;
	item->count--;
	if (item->count <= 0) item = nullptr;
}

static void handleSpecialCraftItem(MinecraftServer *server, shared_ptr<ServerPlayer> player, shared_ptr<CraftItemPacket> packet)
{
	bool craftAnything = app.DebugSettingsOn() && (player->GetDebugOptions() & (1L << eDebugSetting_CraftAnything));
	bool hasCraftingTable = dynamic_cast<CraftingMenu*>(player->containerMenu) != nullptr;

	if (packet->mode == CraftItemPacket::eCraftMode_BannerPatterns || packet->mode == CraftItemPacket::eCraftMode_BannerCopy)
	{
		int sourceSlot = -1;
		for (int i = 0; i < player->inventory->items.length && sourceSlot < 0; i++)
		{
			if (bannerMatchesPatterns(player->inventory->items[i], packet->findBannerAux, packet->findPatternIndexs, packet->findPatternColors))
				sourceSlot = i;
		}
		if (sourceSlot < 0) return;
		shared_ptr<ItemInstance> sourceBanner = player->inventory->items[sourceSlot];

		if (packet->mode == CraftItemPacket::eCraftMode_BannerCopy)
		{
			if (packet->findPatternIndexs.empty()) return;

			int blankSlot = -1;
			for (int i = 0; i < player->inventory->items.length && blankSlot < 0; i++)
			{
				shared_ptr<ItemInstance> item = player->inventory->items[i];
				if (i == sourceSlot || item == nullptr || item->id != Tile::standing_banner_Id) continue;
				if (item->getAuxValue() != packet->findBannerAux) continue;
				if (BannerPatternRecipe::getBannerPatternCount(item) != 0) continue;
				blankSlot = i;
			}
			if (blankSlot < 0 && !craftAnything) return;

			shared_ptr<ItemInstance> copy = ItemInstance::clone(sourceBanner);
			copy->count = 1;
			if (blankSlot >= 0 && !craftAnything) removeOneFromSlot(player, blankSlot);
			if (!player->inventory->add(copy)) player->drop(copy);
			return;
		}

		if (packet->patternIndexs.empty() || packet->patternColors.size() != packet->patternIndexs.size()) return;
		if (BannerPatternRecipe::getBannerPatternCount(sourceBanner) + static_cast<int>(packet->patternIndexs.size()) > 6) return;

		int requiredDyes[16] = {};
		vector<pair<int, int> > specialItems;
		for (size_t i = 0; i < packet->patternIndexs.size(); i++)
		{
			int patternIndex = static_cast<unsigned char>(packet->patternIndexs[i]);
			if (patternIndex >= BannerPatternRecipe::PATTERN_COUNT) return;
			const BannerPatternRecipe::PatternInfo& pattern = BannerPatternRecipe::PATTERNS[patternIndex];
			if (pattern.specialItemId == 0 && !hasCraftingTable)
			{
				server->warn(L"Player " + player->getName() + L" tried to craft a 3x3 banner recipe without a crafting bench");
				return;
			}
			requiredDyes[static_cast<unsigned char>(packet->patternColors[i]) & 15] += countBannerPatternDyes(patternIndex);
			if (pattern.specialItemId != 0) specialItems.push_back(make_pair(pattern.specialItemId, pattern.specialItemAux));
		}

		if (!craftAnything)
		{
			for (int color = 0; color < 16; color++)
			{
				if (requiredDyes[color] > 0 && player->inventory->countResource(Item::dye_Id, color) < requiredDyes[color]) return;
			}
			for (size_t i = 0; i < specialItems.size(); i++)
			{
				int needed = 0;
				for (size_t j = 0; j < specialItems.size(); j++)
					if (specialItems[j] == specialItems[i]) ++needed;
				if (player->inventory->countResource(specialItems[i].first, specialItems[i].second) < needed) return;
			}
		}

		shared_ptr<ItemInstance> newBanner = ItemInstance::clone(sourceBanner);
		newBanner->count = 1;
		for (size_t i = 0; i < packet->patternIndexs.size(); i++)
		{
			int patternIndex = static_cast<unsigned char>(packet->patternIndexs[i]);
			BannerPatternRecipe::addBannerPattern(newBanner, BannerPatternRecipe::PATTERNS[patternIndex].id, packet->patternColors[i] & 15);
		}

		if (!craftAnything)
		{
			for (int color = 0; color < 16; color++)
				for (int j = 0; j < requiredDyes[color]; j++)
					player->inventory->removeResource(Item::dye_Id, color);
			for (size_t i = 0; i < specialItems.size(); i++)
			{
				if (specialItems[i].second == Recipes::ANY_AUX_VALUE) player->inventory->removeResource(specialItems[i].first);
				else player->inventory->removeResource(specialItems[i].first, specialItems[i].second);
			}
			removeOneFromSlot(player, sourceSlot);
		}

		if (!player->inventory->add(newBanner)) player->drop(newBanner);
		return;
	}

	if (packet->mode == CraftItemPacket::eCraftMode_Firework)
	{
		if (packet->ingredients.empty() || packet->ingredients.size() > 9) return;
		if (packet->ingredients.size() > 4 && !hasCraftingTable)
		{
			server->warn(L"Player " + player->getName() + L" tried to craft a 3x3 firework recipe without a crafting bench");
			return;
		}

		vector<int> usedSlots;
		vector<int> usedCounts;
		shared_ptr<CraftingContainer> container = std::make_shared<CraftingContainer>(nullptr, 3, 3);
		for (size_t i = 0; i < packet->ingredients.size(); i++)
		{
			shared_ptr<ItemInstance> wanted = packet->ingredients[i];
			if (wanted == nullptr) return;

			int foundSlot = -1;
			for (int slot = 0; slot < player->inventory->items.length && foundSlot < 0; slot++)
			{
				shared_ptr<ItemInstance> item = player->inventory->items[slot];
				if (item == nullptr || item->id != wanted->id) continue;
				if (item->isStackedByData() && item->getAuxValue() != wanted->getAuxValue()) continue;
				if (!ItemInstance::tagMatches(item, wanted)) continue;
				int used = 0;
				for (size_t u = 0; u < usedSlots.size(); u++)
					if (usedSlots[u] == slot) used = usedCounts[u];
				if (item->count > used || craftAnything) foundSlot = slot;
			}
			if (foundSlot < 0) return;

			bool counted = false;
			for (size_t u = 0; u < usedSlots.size(); u++)
			{
				if (usedSlots[u] == foundSlot)
				{
					usedCounts[u]++;
					counted = true;
				}
			}
			if (!counted)
			{
				usedSlots.push_back(foundSlot);
				usedCounts.push_back(1);
			}

			shared_ptr<ItemInstance> single = ItemInstance::clone(player->inventory->items[foundSlot]);
			single->count = 1;
			container->setItem(static_cast<unsigned int>(i), single);
		}

		shared_ptr<ItemInstance> result = Recipes::getInstance()->getItemFor(container, player->level, Recipes::pFireworksRecipes);
		if (result == nullptr) return;
		result = ItemInstance::clone(result);

		int starSlot = -1;
		if (result->id == Item::firework_charge_Id)
		{
			for (size_t u = 0; u < usedSlots.size() && starSlot < 0; u++)
			{
				shared_ptr<ItemInstance> item = player->inventory->items[usedSlots[u]];
				if (item != nullptr && item->id == Item::firework_charge_Id) starSlot = usedSlots[u];
			}
		}

		if (!craftAnything)
		{
			for (size_t u = 0; u < usedSlots.size(); u++)
				for (int c = 0; c < usedCounts[u]; c++)
					removeOneFromSlot(player, usedSlots[u]);
		}

		result->onCraftedBy(player->level, dynamic_pointer_cast<Player>(player->shared_from_this()), result->count);
		if (starSlot >= 0 && player->inventory->items[starSlot] == nullptr) player->inventory->items[starSlot] = result;
		else if (!player->inventory->add(result)) player->drop(result);
	}
}

void PlayerConnection::handleCraftItem(shared_ptr<CraftItemPacket> packet)
{
	if (packet->mode != CraftItemPacket::eCraftMode_Recipe) {
		handleSpecialCraftItem(server, player, packet);
		if (player->containerMenu != nullptr) player->refreshContainer(player->containerMenu);	} else {
		int iRecipe = packet->recipe;

		if (iRecipe == -1)
			return;

		int recipeCount = (int)Recipes::getInstance()->getRecipies()->size();
		if (iRecipe < 0 || iRecipe >= recipeCount)
			return;

		Recipy::INGREDIENTS_REQUIRED* pRecipeIngredientsRequired = Recipes::getInstance()->getRecipeIngredientsArray();
		shared_ptr<ItemInstance> pTempItemInst = pRecipeIngredientsRequired[iRecipe].pRecipy->assemble(nullptr);

		if (app.DebugSettingsOn() && (player->GetDebugOptions() & (1L << eDebugSetting_CraftAnything)))
		{
			pTempItemInst->onCraftedBy(player->level, dynamic_pointer_cast<Player>(player->shared_from_this()), pTempItemInst->count);
			if (player->inventory->add(pTempItemInst) == false)
			{
				// no room in inventory, so throw it down
				player->drop(pTempItemInst);
			}
		}
		else if (pTempItemInst->id == Item::firework_charge_Id || pTempItemInst->id == Item::fireworks_Id)
		{
			CraftingMenu* menu = static_cast<CraftingMenu*>(player->containerMenu);
			player->openFireworks(menu->getX(), menu->getY(), menu->getZ());
		}
		else
		{


			Recipy::INGREDIENTS_REQUIRED& req = pRecipeIngredientsRequired[iRecipe];
			if (req.iType == RECIPE_TYPE_3x3 && dynamic_cast<CraftingMenu*>(player->containerMenu) == nullptr)
			{
				server->warn(L"Player " + player->getName() + L" tried to craft a 3x3 recipe without a crafting bench");
				return;
			}
			for (int i = 0; i < req.iIngC; i++) {
				int need = req.iIngValA[i];
				int have = player->inventory->countResource(req.iIngIDA[i], req.iIngAuxValA[i]);
				if (have < need) {
					server->warn(L"Player " + player->getName() + L" just tried to craft item " + to_wstring(pTempItemInst->id) + L" with insufficient ingredients");
					return;
				}
			}

			pTempItemInst->onCraftedBy(player->level, dynamic_pointer_cast<Player>(player->shared_from_this()), pTempItemInst->count);

			shared_ptr<ItemInstance> shulkerSource = nullptr;

			// and remove those resources from your inventory
			for (int i = 0; i < pRecipeIngredientsRequired[iRecipe].iIngC; i++)
			{
				for (int j = 0; j < pRecipeIngredientsRequired[iRecipe].iIngValA[i]; j++)
				{
					shared_ptr<ItemInstance> ingItemInst = nullptr;
					// do we need to remove a specific aux value?
					if (pRecipeIngredientsRequired[iRecipe].iIngAuxValA[i] != Recipes::ANY_AUX_VALUE)
					{
						ingItemInst = player->inventory->getResourceItem(pRecipeIngredientsRequired[iRecipe].iIngIDA[i], pRecipeIngredientsRequired[iRecipe].iIngAuxValA[i]);
						player->inventory->removeResource(pRecipeIngredientsRequired[iRecipe].iIngIDA[i], pRecipeIngredientsRequired[iRecipe].iIngAuxValA[i]);
					}
					else
					{
						ingItemInst = player->inventory->getResourceItem(pRecipeIngredientsRequired[iRecipe].iIngIDA[i]);
						player->inventory->removeResource(pRecipeIngredientsRequired[iRecipe].iIngIDA[i]);
					}

					if (ShulkerBoxTileEntity::isShulkerBoxItem(ingItemInst))
					{
						shulkerSource = ingItemInst;
					}

					// 4J Stu - Fix for #13097 - Bug: Milk Buckets are removed when crafting Cake
					if (ingItemInst != nullptr)
					{
						if (ingItemInst->getItem()->hasCraftingRemainingItem())
						{
							// replace item with remaining result
							player->inventory->add(std::make_shared<ItemInstance>(ingItemInst->getItem()->getCraftingRemainingItem()));
						}

					}
				}
			}

			if (shulkerSource != nullptr && shulkerSource->hasTag() && ShulkerBoxTileEntity::isShulkerBoxItem(pTempItemInst))
			{
				pTempItemInst->setTag(static_cast<CompoundTag *>(shulkerSource->getTag()->copy()));
			}

			// 4J Stu - Fix for #13119 - We should add the item after we remove the ingredients
			if (player->inventory->add(pTempItemInst) == false)
			{
				// no room in inventory, so throw it down
				player->drop(pTempItemInst);
			}

			if (pTempItemInst->id == Item::map_Id)
			{
				// 4J Stu - Maps need to have their aux value update, so the client should always be assumed to be wrong
				// This is how the Java works, as the client also incorrectly predicts the auxvalue of the mapItem
				vector<shared_ptr<ItemInstance> > items;
				for (unsigned int i = 0; i < player->containerMenu->slots.size(); i++)
				{
					items.push_back(player->containerMenu->slots.at(i)->getItem());
				}
				player->refreshContainer(player->containerMenu, &items);
			}
			else
			{
				// Do same hack as PlayerConnection::handleContainerClick does - do our broadcast of changes just now, but with a hack so it just thinks it has sent
				// things but hasn't really. This will stop the client getting a message back confirming the current inventory items, which might then arrive
				// after another local change has been made on the client and be stale.
				player->ignoreSlotUpdateHack = true;
				player->containerMenu->broadcastChanges();
				player->broadcastCarriedItem();
				player->ignoreSlotUpdateHack = false;
			}
		}

		// handle achievements
		switch (pTempItemInst->id)
		{
		case Tile::crafting_table_Id:		player->awardStat(GenericStats::buildWorkbench(), GenericStats::param_buildWorkbench());		break;
		case Item::wooden_pickaxe_Id:		player->awardStat(GenericStats::buildPickaxe(), GenericStats::param_buildPickaxe());		break;
		case Tile::furnace_Id:			player->awardStat(GenericStats::buildFurnace(), GenericStats::param_buildFurnace());		break;
			//case Item::wooden_hoe_Id:			player->awardStat(GenericStats::buildHoe(),				GenericStats::param_buildHoe());			break;
		case Item::bread_Id:			player->awardStat(GenericStats::makeBread(), GenericStats::param_makeBread());			break;
		case Item::cake_Id:				player->awardStat(GenericStats::bakeCake(), GenericStats::param_bakeCake());			break;
		case Item::stone_pickaxe_Id:	player->awardStat(GenericStats::buildBetterPickaxe(), GenericStats::param_buildBetterPickaxe());	break;
			//case Item::wooden_sword_Id:		player->awardStat(GenericStats::buildSword(),			GenericStats::param_buildSword());			break;
		case Tile::dispenser_Id:		player->awardStat(GenericStats::dispenseWithThis(), GenericStats::param_dispenseWithThis());	break;
		case Tile::enchanting_table_Id:		player->awardStat(GenericStats::enchantments(), GenericStats::param_enchantments());		break;
		case Tile::bookshelf_Id:		player->awardStat(GenericStats::bookcase(), GenericStats::param_bookcase());			break;
		}
		switch (pTempItemInst->getItem()->getBaseItemType()) {
		case Item::eBaseItemType_hoe:		player->awardStat(GenericStats::buildHoe(), GenericStats::param_buildHoe());			break;
		case Item::eBaseItemType_sword:		player->awardStat(GenericStats::buildSword(), GenericStats::param_buildSword());		break;
		}
		//}
		// ELSE The server thinks the client was wrong...
	}
}


void PlayerConnection::handleTradeItem(shared_ptr<TradeItemPacket> packet)
{
	if (player->containerMenu->containerId == packet->containerId)
	{
		MerchantMenu *menu = static_cast<MerchantMenu *>(player->containerMenu);

		MerchantRecipeList *offers = menu->getMerchant()->getOffers(player);

		if(offers)
		{
			int selectedShopItem = packet->offer;
			if( selectedShopItem < offers->size() )
			{
				MerchantRecipe *activeRecipe = offers->at(selectedShopItem);
				if(!activeRecipe->isDeprecated())
				{
					// Do we have the ingredients?
					shared_ptr<ItemInstance> buyAItem = activeRecipe->getBuyAItem();
					shared_ptr<ItemInstance> buyBItem = activeRecipe->getBuyBItem();

					int buyAMatches = player->inventory->countMatches(buyAItem);
					int buyBMatches = player->inventory->countMatches(buyBItem);
					if( (buyAItem != nullptr && buyAMatches >= buyAItem->count) && (buyBItem == nullptr || buyBMatches >= buyBItem->count) )
					{
						menu->getMerchant()->notifyTrade(activeRecipe);

						// Remove the items we are purchasing with
						player->inventory->removeResources(buyAItem);
						player->inventory->removeResources(buyBItem);

						// Add the item we have purchased
						shared_ptr<ItemInstance> result = activeRecipe->getSellItem()->copy();

						// 4J JEV - Award itemsBought stat.
						player->awardStat(
							GenericStats::itemsBought(result->getItem()->id),
							GenericStats::param_itemsBought(
							result->getItem()->id,
							result->getAuxValue(),
							result->GetCount()
							)
							);

						if (!player->inventory->add(result))
						{
							player->drop(result);
						}
					}
				}
			}
		}
	}
}

INetworkPlayer *PlayerConnection::getNetworkPlayer()
{
	if( connection != nullptr && connection->getSocket() != nullptr) return connection->getSocket()->getPlayer();
	else return nullptr;
}

bool PlayerConnection::isLocal()
{
	if( connection->getSocket() == nullptr )
	{
		return false;
	}
	else
	{
		bool isLocal = connection->getSocket()->isLocal();
		return connection->getSocket()->isLocal();
	}
}

bool PlayerConnection::isGuest()
{
	if( connection->getSocket() == nullptr )
	{
		return false;
	}
	else
	{
		INetworkPlayer *networkPlayer = connection->getSocket()->getPlayer();
		bool isGuest = false;
		if(networkPlayer != nullptr)
		{
			isGuest = networkPlayer->IsGuest() == TRUE;
		}
		return isGuest;
	}
}

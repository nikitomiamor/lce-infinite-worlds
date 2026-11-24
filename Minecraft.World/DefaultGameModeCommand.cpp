#include "stdafx.h"
#include "net.minecraft.commands.h"
#include "../Minecraft.Client/MinecraftServer.h"
#include "../Minecraft.Client/ServerLevel.h"
#include "../Minecraft.Client/ServerPlayer.h"
#include "../Minecraft.Client/PlayerList.h"
#include "LevelSettings.h"
#include "net.minecraft.world.level.storage.h"
#include "net.minecraft.network.packet.h"
#include "DefaultGameModeCommand.h"

EGameCommand DefaultGameModeCommand::getId()
{
	return eGameCommand_DefaultGameMode;
}

void DefaultGameModeCommand::execute(shared_ptr<CommandSender> source, byteArray commandData)
{
	ByteArrayInputStream bais(commandData);
	DataInputStream dis(&bais);
	int gameTypeId = dis.readByte();
	GameType *gameType = GameType::byId(gameTypeId);
	if (gameType == nullptr) return;

	doSetGameType(gameType);
	app.SetGameHostOption(eGameHostOption_GameType, gameType->getId());
}

void DefaultGameModeCommand::doSetGameType(GameType *newGameType)
{
	MinecraftServer *server = MinecraftServer::getInstance();
	for (unsigned int i = 0; i < server->levels.length; i++)
	{
		if (server->levels[i] != nullptr)
		{
			server->levels[i]->getLevelData()->setGameType(newGameType);
		}
	}

	if (server->getForceGameType())
	{
		for (auto &player : server->getPlayers()->players)
		{
			if (player == nullptr) continue;
			player->setGameMode(newGameType);
			player->fallDistance = 0;
		}
	}
}

shared_ptr<GameCommandPacket> DefaultGameModeCommand::preparePacket(int gameType)
{
	ByteArrayOutputStream baos;
	DataOutputStream dos(&baos);
	dos.writeByte(gameType);
	return std::make_shared<GameCommandPacket>(eGameCommand_DefaultGameMode, baos.toByteArray());
}

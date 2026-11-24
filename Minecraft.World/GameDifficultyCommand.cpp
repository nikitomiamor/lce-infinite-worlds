#include "stdafx.h"
#include "net.minecraft.commands.h"
#include "../Minecraft.Client/MinecraftServer.h"
#include "../Minecraft.Client/ServerLevel.h"
#include "../Minecraft.Client/PlayerList.h"
#include "net.minecraft.network.packet.h"
#include "GameDifficultyCommand.h"

EGameCommand GameDifficultyCommand::getId()
{
	return eGameCommand_GameDifficulty;
}

int GameDifficultyCommand::getPermissionLevel()
{
	return LEVEL_GAMEMASTERS;
}

void GameDifficultyCommand::execute(shared_ptr<CommandSender> source, byteArray commandData)
{
	ByteArrayInputStream bais(commandData);
	DataInputStream dis(&bais);
	int difficulty = dis.readInt();
	if (difficulty < 0 || difficulty > 3) return;

	app.SetGameHostOption(eGameHostOption_Difficulty, difficulty);

	MinecraftServer *server = MinecraftServer::getInstance();
	for (unsigned int i = 0; i < server->levels.length; i++)
	{
		if (server->levels[i] != nullptr)
		{
			server->levels[i]->difficulty = difficulty;
		}
	}

	server->getPlayers()->broadcastAll(std::make_shared<ServerSettingsChangedPacket>(ServerSettingsChangedPacket::HOST_DIFFICULTY, difficulty));
}

shared_ptr<GameCommandPacket> GameDifficultyCommand::preparePacket(int difficulty)
{
	ByteArrayOutputStream baos;
	DataOutputStream dos(&baos);
	dos.writeInt(difficulty);
	return std::make_shared<GameCommandPacket>(eGameCommand_GameDifficulty, baos.toByteArray());
}

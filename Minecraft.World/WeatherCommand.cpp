#include "stdafx.h"
#include "net.minecraft.commands.h"
#include "../Minecraft.Client/MinecraftServer.h"
#include "../Minecraft.Client/ServerLevel.h"
#include "../Minecraft.Client/PlayerList.h"
#include "net.minecraft.world.level.h"
#include "net.minecraft.world.level.storage.h"
#include "net.minecraft.network.packet.h"
#include "WeatherCommand.h"

EGameCommand WeatherCommand::getId()
{
	return eGameCommand_Weather;
}

int WeatherCommand::getPermissionLevel()
{
	return LEVEL_GAMEMASTERS;
}

void WeatherCommand::execute(shared_ptr<CommandSender> source, byteArray commandData)
{
	ByteArrayInputStream bais(commandData);
	DataInputStream dis(&bais);
	int weather = dis.readByte();

	ServerLevel *level = MinecraftServer::getInstance()->levels[0];
	if (level == nullptr) return;
	LevelData *levelData = level->getLevelData();

	Random random;
	int duration = random.nextInt(600) * 20 + 6000;
	bool wasRaining = levelData->isRaining();
	bool wasThundering = levelData->isThundering();
	levelData->setRainTime(duration);
	levelData->setThunderTime(duration);
	levelData->setRaining(weather >= 1);
	levelData->setThundering(weather == 2);

	PlayerList *players = MinecraftServer::getInstance()->getPlayers();
	if (players == nullptr) return;
	if (wasRaining != levelData->isRaining())
	{
		players->broadcastAll(std::make_shared<GameEventPacket>(levelData->isRaining() ? GameEventPacket::START_RAINING : GameEventPacket::STOP_RAINING, 0), 0);
	}
	if (wasThundering != levelData->isThundering())
	{
		players->broadcastAll(std::make_shared<GameEventPacket>(GameEventPacket::THUNDER_LEVEL_CHANGE, levelData->isThundering() ? 1 : 0), 0);
	}
}

shared_ptr<GameCommandPacket> WeatherCommand::preparePacket(int weather)
{
	ByteArrayOutputStream baos;
	DataOutputStream dos(&baos);
	dos.writeByte(weather);
	return std::make_shared<GameCommandPacket>(eGameCommand_Weather, baos.toByteArray());
}

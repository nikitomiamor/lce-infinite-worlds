#pragma once

#include "GameModeCommand.h"

class GameType;

class DefaultGameModeCommand : public GameModeCommand
{
public:
	virtual EGameCommand getId();
	virtual void execute(shared_ptr<CommandSender> source, byteArray commandData);
	static shared_ptr<GameCommandPacket> preparePacket(int gameType);

protected:
	void doSetGameType(GameType *newGameType);
};
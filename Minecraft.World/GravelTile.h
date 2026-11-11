#pragma once
#include "HeavyTile.h"

class Random;

class GravelTile : public HeavyTile
{
public:
	virtual unsigned int getDustColor(int data);
	GravelTile(int type);
	virtual int getResource(int data, Random *random, int playerBonusLevel);
};

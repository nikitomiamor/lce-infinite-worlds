#include "stdafx.h"
#include "net.minecraft.world.entity.monster.h"
#include "HellBiome.h"
#include "../Minecraft.Client/Minecraft.h"

HellBiome::HellBiome(int id) : Biome(id)
{
	enemies.clear();
	friendlies.clear();
	friendlies_chicken.clear();	// 4J added
	friendlies_wolf.clear(); 	// 4J added
	waterFriendlies.clear();
	ambientFriendlies.clear();

	enemies.push_back(new MobSpawnerData(eTYPE_GHAST, 50, 4, 4));
	enemies.push_back(new MobSpawnerData(eTYPE_PIGZOMBIE, 100, 4, 4));
	enemies.push_back(new MobSpawnerData(eTYPE_LAVASLIME, 1, 4, 4));
	enemies.push_back(new MobSpawnerData(eTYPE_SKELETON, 1, 4, 4));
	enemies.push_back(new MobSpawnerData(eTYPE_ENDERMAN, 1, 1, 4));
}

int HellBiome::getSkyColor(float temp)
{
	return 0;
}

bool HellBiome::getBiomeFogColor(float td, float &r, float &g, float &b)
{
	int colour = Minecraft::GetInstance()->getColourTable()->getColor(eMinecraftColour_Nether_Fog_Colour);
	r = ((colour >> 16) & 0xff) / 256.0f;
	g = ((colour >> 8) & 0xff) / 256.0f;
	b = (colour & 0xff) / 256.0f;
	return true;
}

bool HellBiome::isFoggy()
{
	return true;
}

bool HellBiome::isNatural()
{
	return false;
}

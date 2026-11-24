#include "stdafx.h"
#include "TheEndBiome.h"
#include "../Minecraft.Client/Minecraft.h"
#include "TheEndBiomeDecorator.h"
#include "net.minecraft.world.entity.monster.h"
#include "net.minecraft.world.level.tile.h"

TheEndBiome::TheEndBiome(int id) : Biome(id)
{
	enemies.clear();
	friendlies.clear();
	friendlies_chicken.clear();	// 4J added
	friendlies_wolf.clear(); 	// 4J added
	waterFriendlies.clear();
	ambientFriendlies.clear();

	enemies.push_back(new MobSpawnerData(eTYPE_ENDERMAN, 10, 4, 4));
	topMaterial = static_cast<byte>(Tile::dirt_Id);
	material = static_cast<byte>(Tile::dirt_Id);

	decorator = new TheEndBiomeDecorator(this);
}

// 4J Stu - Don't need override
//int TheEndBiome::getSkyColor(float temp)
//{
//	return 0x000000;
//}

bool TheEndBiome::getBiomeFogColor(float td, float &r, float &g, float &b)
{
	int colour = Minecraft::GetInstance()->getColourTable()->getColor(eMinecraftColour_End_Fog_Colour);
	r = ((colour >> 16) & 0xff) / 255.0f * 0.15f;
	g = ((colour >> 8) & 0xff) / 255.0f * 0.15f;
	b = (colour & 0xff) / 255.0f * 0.15f;
	return true;
}

bool TheEndBiome::isNatural()
{
	return false;
}

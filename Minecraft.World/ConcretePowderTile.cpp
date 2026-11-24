#include "stdafx.h"
#include "net.minecraft.world.level.h"
#include "net.minecraft.world.item.h"
#include "IconRegister.h"
#include "ColoredTile.h"
#include "ConcretePowderTile.h"

ConcretePowderTile::ConcretePowderTile(int id) : HeavyTile(id, Material::sand)
{
	for (int i = 0; i < 16; i++) icons[i] = nullptr;
}

Icon *ConcretePowderTile::getTexture(int face, int data)
{
	return icons[data & 15];
}

void ConcretePowderTile::registerIcons(IconRegister *iconRegister)
{
	for (int i = 0; i < 16; i++)
	{
		icons[i] = iconRegister->registerIcon(getIconName() + L"_" + DyePowderItem::COLOR_TEXTURES[ColoredTile::getItemAuxValueForTileData(i)]);
	}
}

int ConcretePowderTile::getSpawnResourcesAuxValue(int data)
{
	return data;
}

bool ConcretePowderTile::tryTouchWater(Level *level, int x, int y, int z)
{
	static const int off[5][3] = { { 0, 1, 0 }, { 0, 0, -1 }, { 0, 0, 1 }, { -1, 0, 0 }, { 1, 0, 0 } };
	for (int i = 0; i < 5; i++)
	{
		if (level->getMaterial(x + off[i][0], y + off[i][1], z + off[i][2]) == Material::water)
		{
			level->setTileAndData(x, y, z, Tile::concrete_Id, level->getData(x, y, z), Tile::UPDATE_ALL);
			return true;
		}
	}
	return false;
}

void ConcretePowderTile::onPlace(Level *level, int x, int y, int z)
{
	if (!tryTouchWater(level, x, y, z))
	{
		HeavyTile::onPlace(level, x, y, z);
	}
}

void ConcretePowderTile::neighborChanged(Level *level, int x, int y, int z, int type)
{
	if (!tryTouchWater(level, x, y, z))
	{
		HeavyTile::neighborChanged(level, x, y, z, type);
	}
}

void ConcretePowderTile::onLand(Level *level, int xt, int yt, int zt, int data)
{
	tryTouchWater(level, xt, yt, zt);
}

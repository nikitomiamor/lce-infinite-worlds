#pragma once
#include "HeavyTile.h"

class ConcretePowderTile : public HeavyTile
{
	friend class ChunkRebuildData;
private:
	Icon *icons[16];

	bool tryTouchWater(Level *level, int x, int y, int z);

public:
	ConcretePowderTile(int id);

	virtual Icon *getTexture(int face, int data) override;
	virtual void registerIcons(IconRegister *iconRegister) override;
	virtual int getSpawnResourcesAuxValue(int data) override;
	virtual void onPlace(Level *level, int x, int y, int z) override;
	virtual void neighborChanged(Level *level, int x, int y, int z, int type) override;
	virtual void onLand(Level *level, int xt, int yt, int zt, int data) override;
};

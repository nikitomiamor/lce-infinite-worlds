#pragma once
#include "BaseEntityTile.h"

class Player;

class ShulkerBoxTile : public BaseEntityTile
{
private:
	int color;

public:
	ShulkerBoxTile(int id, int color);

	int getDyeColor();
	int getBoxRGB();
	virtual int getColor(int auxData);
	virtual int getColor(LevelSource *level, int x, int y, int z);
	virtual int getColor(LevelSource *level, int x, int y, int z, int data);

	virtual bool isSolidRender(bool isServerLevel = false);
	virtual bool isCubeShaped();
	virtual int getRenderShape();
	virtual shared_ptr<TileEntity> newTileEntity(Level *level);
	virtual bool TestUse();
	virtual bool use(Level *level, int x, int y, int z, shared_ptr<Player> player, int clickedFace, float clickX, float clickY, float clickZ, bool soundOnly = false);
	virtual int getPlacedOnFaceDataValue(Level *level, int x, int y, int z, int face, float clickX, float clickY, float clickZ, int itemValue);
	virtual void setPlacedBy(Level *level, int x, int y, int z, shared_ptr<LivingEntity> by, shared_ptr<ItemInstance> itemInstance);
	virtual void playerWillDestroy(Level *level, int x, int y, int z, int data, shared_ptr<Player> player);
	virtual void onRemove(Level *level, int x, int y, int z, int id, int data);
	virtual int getResourceCount(Random *random);
	virtual int getPistonPushReaction();
	virtual bool hasAnalogOutputSignal();
	virtual int getAnalogOutputSignal(Level *level, int x, int y, int z, int dir);
	virtual int cloneTileData(Level *level, int x, int y, int z);
	virtual void registerIcons(IconRegister *iconRegister);
	virtual void updateShape(LevelSource *level, int x, int y, int z, int forceData = -1, shared_ptr<TileEntity> forceEntity = shared_ptr<TileEntity>());
	virtual AABB *getAABB(Level *level, int x, int y, int z);
	virtual AABB *getTileAABB(Level *level, int x, int y, int z);
};

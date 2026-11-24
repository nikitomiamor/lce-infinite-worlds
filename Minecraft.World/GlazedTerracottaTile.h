#pragma once
#include "Tile.h"

class GlazedTerracottaTile : public Tile
{
public:
	GlazedTerracottaTile(int id);

	virtual int getRenderShape() override;
	virtual void setPlacedBy(Level *level, int x, int y, int z, shared_ptr<LivingEntity> by, shared_ptr<ItemInstance> itemInstance) override;
	virtual int getSpawnResourcesAuxValue(int data) override;
	virtual int getPistonPushReaction() override;
};

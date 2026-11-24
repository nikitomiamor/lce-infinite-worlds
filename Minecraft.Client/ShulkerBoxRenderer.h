#pragma once
#include "TileEntityRenderer.h"

class ShulkerModel;

class ShulkerBoxRenderer : public TileEntityRenderer
{
private:
	static ResourceLocation SHULKER_BOX_LOCATION;
	ShulkerModel *model;

	void renderParts(float progress, bool useCompiled);

public:
	ShulkerBoxRenderer();
	virtual ~ShulkerBoxRenderer();

	void render(shared_ptr<TileEntity> tileEntity, double x, double y, double z, float a, bool setColor, float alpha = 1.0f, bool useCompiled = true);
};

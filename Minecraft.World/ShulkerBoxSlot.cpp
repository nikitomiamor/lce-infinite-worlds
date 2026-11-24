#include "stdafx.h"
#include "Container.h"
#include "net.minecraft.world.item.h"
#include "ShulkerBoxTileEntity.h"
#include "ShulkerBoxSlot.h"

ShulkerBoxSlot::ShulkerBoxSlot(shared_ptr<Container> container, int slot, int x, int y) : Slot(container, slot, x, y)
{
}

bool ShulkerBoxSlot::mayPlace(shared_ptr<ItemInstance> item)
{
	return !ShulkerBoxTileEntity::isShulkerBoxItem(item);
}

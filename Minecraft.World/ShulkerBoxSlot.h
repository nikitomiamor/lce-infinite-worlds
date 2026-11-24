#pragma once
#include "Slot.h"

class ShulkerBoxSlot : public Slot
{
public:
	ShulkerBoxSlot(shared_ptr<Container> container, int slot, int x, int y);
	virtual bool mayPlace(shared_ptr<ItemInstance> item);
};

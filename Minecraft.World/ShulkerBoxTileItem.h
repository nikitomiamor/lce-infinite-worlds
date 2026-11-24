#pragma once
#include "TileItem.h"

class ShulkerBoxTileItem : public TileItem
{
public:
	ShulkerBoxTileItem(int id);
	virtual void appendHoverText(shared_ptr<ItemInstance> itemInstance, shared_ptr<Player> player, vector<HtmlString> *lines, bool advanced);
};

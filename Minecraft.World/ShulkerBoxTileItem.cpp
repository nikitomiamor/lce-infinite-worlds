#include "stdafx.h"
#include "com.mojang.nbt.h"
#include "net.minecraft.world.item.h"
#include "HtmlString.h"
#include "ShulkerBoxTileEntity.h"
#include "ShulkerBoxTileItem.h"

ShulkerBoxTileItem::ShulkerBoxTileItem(int id) : TileItem(id)
{
	setMaxStackSize(1);
}

void ShulkerBoxTileItem::appendHoverText(shared_ptr<ItemInstance> itemInstance, shared_ptr<Player> player, vector<HtmlString> *lines, bool advanced)
{
	TileItem::appendHoverText(itemInstance, player, lines, advanced);

	if (itemInstance == nullptr || !itemInstance->hasTag()) return;
	CompoundTag *tag = itemInstance->getTag();
	if (!tag->contains(L"BlockEntityTag")) return;
	CompoundTag *blockEntityTag = tag->getCompound(L"BlockEntityTag");
	if (!blockEntityTag->contains(L"Items")) return;

	ListTag<CompoundTag> *items = (ListTag<CompoundTag> *) blockEntityTag->getList(L"Items");
	int displayedItems = 0;
	int totalItems = 0;
	for (int i = 0; i < items->size(); i++)
	{
		CompoundTag *itemTag = items->get(i);
		if ((itemTag->getByte(L"Slot") & 0xff) >= ShulkerBoxTileEntity::CONTAINER_SIZE) continue;
		shared_ptr<ItemInstance> item = ItemInstance::fromTag(itemTag);
		if (item == nullptr || item->count <= 0) continue;

		totalItems++;
		if (displayedItems > 4) continue;
		displayedItems++;

		wchar_t text[256];
		swprintf(text, 256, L"%ls x%d", item->getHoverName().c_str(), item->count);
		lines->push_back(HtmlString(text));
	}

	if (totalItems - displayedItems > 0)
	{
		wstring moreText = app.GetString(IDS_SHULKER_BOX_MORE);
		wchar_t text[256];
		swprintf(text, 256, moreText.c_str(), totalItems - displayedItems);
		lines->push_back(HtmlString(text, eMinecraftColour_NOT_SET, true));
	}
}

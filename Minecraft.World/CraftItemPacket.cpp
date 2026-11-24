#include "stdafx.h"
#include <iostream>
#include "InputOutputStream.h"
#include "net.minecraft.world.item.h"
#include "PacketListener.h"
#include "CraftItemPacket.h"
#include "BannerPatternRecipe.h"

CraftItemPacket::~CraftItemPacket()
{
}

CraftItemPacket::CraftItemPacket()
{
	mode = eCraftMode_Recipe;
	recipe = -1;
	uid = 0;
	findBannerAux = 0;
}

CraftItemPacket::CraftItemPacket(int recipe, short uid)
{
	this->mode = eCraftMode_Recipe;
	this->recipe = recipe;
	this->uid = uid;
	this->findBannerAux = 0;
}

CraftItemPacket::CraftItemPacket(shared_ptr<ItemInstance> craftingBanner, vector<IUIScene_CraftingMenu::PreviewBannerData>& data, short uid)
{
	this->mode = eCraftMode_BannerPatterns;
	this->recipe = -1;
	this->uid = uid;
	setFindBanner(craftingBanner);

	for (IUIScene_CraftingMenu::PreviewBannerData& entry : data)
	{
		this->patternIndexs.push_back(entry.id);
		this->patternColors.push_back(entry.color);
	}
}

CraftItemPacket::CraftItemPacket(shared_ptr<ItemInstance> copyBanner, short uid)
{
	this->mode = eCraftMode_BannerCopy;
	this->recipe = -1;
	this->uid = uid;
	setFindBanner(copyBanner);
}

CraftItemPacket::CraftItemPacket(const vector<shared_ptr<ItemInstance> >& customIngredients, short uid)
{
	this->mode = eCraftMode_Firework;
	this->recipe = -1;
	this->uid = uid;
	this->findBannerAux = 0;
	for (size_t i = 0; i < customIngredients.size() && i < MAX_CUSTOM_INGREDIENTS; ++i)
	{
		if (customIngredients[i] != nullptr)
			ingredients.push_back(customIngredients[i]);
	}
}

void CraftItemPacket::setFindBanner(shared_ptr<ItemInstance> banner)
{
	findBannerAux = banner != nullptr ? banner->getAuxValue() : 0;
	if (banner != nullptr)
	{
		findPatternIndexs = BannerPatternRecipe::getBannerPatternIndexs(banner);
		findPatternColors = BannerPatternRecipe::getBannerColorIndexs(banner);
	}
}

void CraftItemPacket::writeChars(DataOutputStream *dos, const vector<char>& values)
{
	dos->writeChar(static_cast<int>(values.size()));
	for (size_t i = 0; i < values.size(); i++)
		dos->writeChar(values[i]);
}

void CraftItemPacket::readChars(DataInputStream *dis, vector<char>& values)
{
	int size = dis->readChar() & 0xFF;
	for (int i = 0; i < size; i++)
		values.push_back(static_cast<char>(dis->readChar()));
}

void CraftItemPacket::handle(PacketListener *listener)
{
	listener->handleCraftItem(shared_from_this());
}

void CraftItemPacket::read(DataInputStream *dis)
{
	mode = static_cast<unsigned char>(dis->readByte());
	uid = dis->readShort();

	switch (mode)
	{
	case eCraftMode_BannerPatterns:
		findBannerAux = dis->readShort();
		readChars(dis, findPatternIndexs);
		readChars(dis, findPatternColors);
		readChars(dis, patternIndexs);
		readChars(dis, patternColors);
		break;
	case eCraftMode_BannerCopy:
		findBannerAux = dis->readShort();
		readChars(dis, findPatternIndexs);
		readChars(dis, findPatternColors);
		break;
	case eCraftMode_Firework:
		{
			int count = dis->readByte() & 0xFF;
			for (int i = 0; i < count && i < MAX_CUSTOM_INGREDIENTS; i++)
			{
				shared_ptr<ItemInstance> item = readItem(dis);
				if (item != nullptr)
					ingredients.push_back(item);
			}
		}
		break;
	default:
		recipe = dis->readInt();
		break;
	}
}

void CraftItemPacket::write(DataOutputStream *dos)
{
	dos->writeByte(mode);
	dos->writeShort(uid);

	switch (mode)
	{
	case eCraftMode_BannerPatterns:
		dos->writeShort(findBannerAux);
		writeChars(dos, findPatternIndexs);
		writeChars(dos, findPatternColors);
		writeChars(dos, patternIndexs);
		writeChars(dos, patternColors);
		break;
	case eCraftMode_BannerCopy:
		dos->writeShort(findBannerAux);
		writeChars(dos, findPatternIndexs);
		writeChars(dos, findPatternColors);
		break;
	case eCraftMode_Firework:
		dos->writeByte(static_cast<int>(ingredients.size()));
		for (size_t i = 0; i < ingredients.size(); i++)
			writeItem(ingredients[i], dos);
		break;
	default:
		dos->writeInt(recipe);
		break;
	}
}

int CraftItemPacket::getEstimatedSize()
{
	switch (mode)
	{
	case eCraftMode_BannerPatterns:
		return 1 + 2 + 2 + (findPatternIndexs.size() + 1) + (findPatternColors.size() + 1) + (patternIndexs.size() + 1) + (patternColors.size() + 1);
	case eCraftMode_BannerCopy:
		return 1 + 2 + 2 + (findPatternIndexs.size() + 1) + (findPatternColors.size() + 1);
	case eCraftMode_Firework:
		return 1 + 2 + 1 + static_cast<int>(ingredients.size()) * 64;
	default:
		return 1 + 2 + 4;
	}
}

#include "stdafx.h"
#include "com.mojang.nbt.h"
#include "net.minecraft.locale.h"
#include "net.minecraft.stats.h"
#include "net.minecraft.world.entity.h"
#include "net.minecraft.world.entity.ai.attributes.h"
#include "net.minecraft.world.entity.monster.h"
#include "net.minecraft.world.entity.player.h"
#include "net.minecraft.world.level.h"
#include "net.minecraft.world.level.tile.h"
#include "ShulkerBoxTileEntity.h"
#include "net.minecraft.world.item.h"
#include "net.minecraft.world.item.enchantment.h"
#include "Item.h"
#include "ItemInstance.h"
#include "HtmlString.h"
#include "../Minecraft.Client/Common/Consoles_App.h"
#include "ItemNameMap.h"
#include <cwctype>
#include <string>

namespace
{
wstring NormalizeItemNameId(const wstring &rawName)
{
	if (rawName.empty())
	{
		return rawName;
	}

	wstring normalized = rawName;
	for (size_t i = 0; i < normalized.size(); ++i)
	{
		normalized[i] = static_cast<wchar_t>(towlower(normalized[i]));
	}

	size_t namespaceSep = normalized.find(L':');
	if (namespaceSep != wstring::npos && namespaceSep + 1 < normalized.size())
	{
		normalized = normalized.substr(namespaceSep + 1);
	}

	return normalized;
}

wstring ToSnakeCase(const wstring &value)
{
	if (value.empty())
	{
		return value;
	}

	wstring out;
	out.reserve(value.size() * 2);
	for (size_t i = 0; i < value.size(); ++i)
	{
		const wchar_t c = value[i];
		if (c >= L'A' && c <= L'Z')
		{
			if (i > 0)
			{
				out.push_back(L'_');
			}
			out.push_back(static_cast<wchar_t>(towlower(c)));
		}
		else
		{
			out.push_back(c);
		}
	}

	return NormalizeItemNameId(out);
}

int ResolveLegacyItemIdFromStringName(const wstring &rawName)
{
	const wstring name = NormalizeItemNameId(rawName);
	int id = GetItemIdByName(name);
	if (id >= 0)
	{
		return id;
	}

	const wstring snakeName = ToSnakeCase(rawName);
	return GetItemIdByName(snakeName);
}

int ParseNumericItemId(const wstring &idString, bool &parsed)
{
	parsed = false;
	if (idString.empty())
	{
		return 0;
	}

	try
	{
		size_t parseEnd = 0;
		long parsedValue = std::stol(idString, &parseEnd, 10);
		if (parseEnd == idString.size())
		{
			parsed = true;
			return static_cast<int>(parsedValue);
		}
	}
	catch (...)
	{
	}

	return 0;
}

int ByteSwapShortToInt(short value)
{
	unsigned short raw = static_cast<unsigned short>(value);
	unsigned short swapped = static_cast<unsigned short>((raw >> 8) | (raw << 8));
	return static_cast<int>(swapped);
}
}

const wstring ItemInstance::ATTRIBUTE_MODIFIER_FORMAT = L"#.###";

const wchar_t *ItemInstance::TAG_ENCH_ID = L"id";
const wchar_t *ItemInstance::TAG_ENCH_LEVEL = L"lvl";

void ItemInstance::_init(int id, int count, int auxValue)
{
	this->popTime = 0;
	this->id = id;
	this->count = count;
	this->auxValue = auxValue;
	this->tag = nullptr;
	this->frame = nullptr;
	// 4J-PB - for trading menu
	this->m_bForceNumberDisplay=false;
}

ItemInstance::ItemInstance(Tile *tile)
{
	_init(tile->id, 1, 0);
}

ItemInstance::ItemInstance(Tile *tile, int count)
{
	_init(tile->id, count, 0);
}
// 4J-PB - added
ItemInstance::ItemInstance(MapItem *item, int count)
{
	_init(item->id, count, 0);
}

ItemInstance::ItemInstance(Tile *tile, int count, int auxValue)
{
	_init(tile->id, count, auxValue);
}

ItemInstance::ItemInstance(Item *item)
{
	_init(item->id, 1, 0);
}



ItemInstance::ItemInstance(Item *item, int count)
{
	_init(item->id, count, 0);
}

ItemInstance::ItemInstance(Item *item, int count, int auxValue)
{
	_init(item->id, count, auxValue);
}

ItemInstance::ItemInstance(int id, int count, int damage)
{
	_init(id,count,damage);
	if (auxValue < 0)
	{
		auxValue = 0;
	}
}

shared_ptr<ItemInstance> ItemInstance::fromTag(CompoundTag *itemTag)
{
	if (!itemTag)
	{
		app.DebugPrintf("[ItemInstance] NULL itemTag\n");
		return nullptr;
	}

	shared_ptr<ItemInstance> itemInstance = shared_ptr<ItemInstance>(new ItemInstance());
	itemInstance->load(itemTag);

	Item *item = itemInstance->getItem();
	if (item == nullptr && itemInstance->id != 0) // air is not relevant
	{
		app.DebugPrintf("[ItemInstance] Missing item while loading: id=%d count=%d damage=%d\n", itemInstance->id, itemInstance->count, itemInstance->auxValue);
	}

	return item != nullptr ? itemInstance : nullptr;
}

ItemInstance::~ItemInstance()
{
	if (tag != nullptr) {
		delete tag;
		tag = nullptr;
	}
}

shared_ptr<ItemInstance> ItemInstance::remove(int count)
{
	shared_ptr<ItemInstance> ii = std::make_shared<ItemInstance>(id, count, auxValue);
	if (tag != nullptr) ii->tag = static_cast<CompoundTag *>(tag->copy());
	this->count -= count;

	// 4J Stu Fix for duplication glitch, make sure that item count is in range
	if(this->count <= 0)
	{
		this->count = 0;
	}
	return ii;
}

Item *ItemInstance::getItem() const
{
	if (id < 0 || id >= Item::items.length)
	{
		return nullptr;
	}

	return Item::items[id];
}

Icon *ItemInstance::getIcon()
{
	return getItem()->getIcon(shared_from_this());
}

int ItemInstance::getIconType()
{
	return getItem()->getIconType();
}

bool ItemInstance::useOn(shared_ptr<Player> player, Level *level, int x, int y, int z, int face, float clickX, float clickY, float clickZ, bool bTestUseOnOnly)
{
	return getItem()->useOn(shared_from_this(), player, level, x, y, z, face, clickX, clickY, clickZ, bTestUseOnOnly);
}

float ItemInstance::getDestroySpeed(Tile *tile)
{
	return getItem()->getDestroySpeed(shared_from_this(), tile);
}

bool ItemInstance::TestUse(shared_ptr<ItemInstance> itemInstance, Level *level, shared_ptr<Player> player)
{
	return getItem()->TestUse( itemInstance, level, player);
}

shared_ptr<ItemInstance> ItemInstance::use(Level *level, shared_ptr<Player> player)
{
	return getItem()->use(shared_from_this(), level, player);
}

shared_ptr<ItemInstance> ItemInstance::useTimeDepleted(Level *level, shared_ptr<Player> player)
{
	return getItem()->useTimeDepleted(shared_from_this(), level, player);
}

CompoundTag *ItemInstance::save(CompoundTag *compoundTag)
{
	compoundTag->putShort(L"id", static_cast<short>(id));
	compoundTag->putByte(L"Count", static_cast<byte>(count));
	compoundTag->putShort(L"Damage", static_cast<short>(auxValue));
	if (tag != nullptr) compoundTag->put(L"tag", tag->copy());
	return compoundTag;
}

void ItemInstance::load(CompoundTag *compoundTag)
{
	popTime = 0;
	id = 0;
	Tag *idTag = compoundTag->get(L"id");
	if (idTag != nullptr)
	{
		switch (idTag->getId())
		{
		case Tag::TAG_Int:
			id = compoundTag->getInt(L"id");
			break;
		case Tag::TAG_Short:
		{
			short rawId = compoundTag->getShort(L"id");
			id = rawId;

			if ((id < 0 || id >= Item::items.length || Item::items[id] == nullptr) && rawId != 0)
			{
				int swappedId = ByteSwapShortToInt(rawId);
				if (swappedId >= 0 && swappedId < Item::items.length && Item::items[swappedId] != nullptr)
				{
					app.DebugPrintf("[ItemInstance] Recovered byte-swapped short item id: raw=%d swapped=%d\n", id, swappedId);
					id = swappedId;
				}
			}
			break;
		}
		case Tag::TAG_String:
		{
			wstring idString = compoundTag->getString(L"id");

			int mappedId = ResolveLegacyItemIdFromStringName(idString);
			if (mappedId >= 0)
			{
				id = mappedId;
				break;
			}

			bool parsedNumeric = false;
			id = ParseNumericItemId(idString, parsedNumeric);
			if (!parsedNumeric)
			{
				app.DebugPrintf("[ItemInstance] Unsupported string item id '%ls' (expected numeric legacy id)\n", idString.c_str());
				id = 0;
			}
			break;
		}
		default:
			app.DebugPrintf("[ItemInstance] Unsupported item id tag type %d\n", idTag->getId());
			id = 0;
			break;
		}
	}
//	else
//	{
//		app.DebugPrintf("[ItemInstance] Missing item id tag\n");
//	}

	count = compoundTag->getByte(L"Count");
	auxValue = compoundTag->getShort(L"Damage");
	if (auxValue < 0)
	{
		auxValue = 0;
	}
	if (compoundTag->contains(L"tag"))
	{
		delete tag;
		tag = static_cast<CompoundTag *>(compoundTag->getCompound(L"tag")->copy());
	}
}

int ItemInstance::getMaxStackSize() const
{
	return getItem()->getMaxStackSize();
}

bool ItemInstance::isStackable()
{
	return getMaxStackSize() > 1 && (!isDamageableItem() || !isDamaged());
}

bool ItemInstance::isDamageableItem()
{
	return Item::items[id]->getMaxDamage() > 0;
}

/**
* Returns true if this item type only can be stacked with items that have
* the same auxValue data.
*
* @return
*/

bool ItemInstance::isStackedByData()
{
	return Item::items[id]->isStackedByData();
}

bool ItemInstance::isDamaged()
{
	return isDamageableItem() && auxValue > 0;
}

int ItemInstance::getDamageValue()
{
	return auxValue;
}

int ItemInstance::getAuxValue() const
{
	return auxValue;
}

void ItemInstance::setAuxValue(int value)
{
	auxValue = value;
	if (auxValue < 0)
	{
		auxValue = 0;
	}
}

void ItemInstance::setRawAuxValue(int value)
{
	auxValue = value;
}

int ItemInstance::getMaxDamage()
{
	return Item::items[id]->getMaxDamage();
}

bool ItemInstance::hurt(int dmg, Random *random)
{
	if (!isDamageableItem())
	{
		return false;
	}

	if (dmg > 0)
	{
		int level = EnchantmentHelper::getEnchantmentLevel(Enchantment::digDurability->id, shared_from_this());

		int drop = 0;
		for (int y = 0; level > 0 && y < dmg; y++)
		{
			if (DigDurabilityEnchantment::shouldIgnoreDurabilityDrop(shared_from_this(), level, random))
			{
				drop++;
			}
		}
		dmg -= drop;

		if (dmg <= 0) return false;
	}

	auxValue += dmg;

	return auxValue > getMaxDamage();
}

void ItemInstance::hurtAndBreak(int dmg, shared_ptr<LivingEntity> owner)
{
	shared_ptr<Player> player = dynamic_pointer_cast<Player>(owner);
	if (player != nullptr && player->abilities.instabuild) return;
	if (!isDamageableItem()) return;

	if (hurt(dmg, owner->getRandom()))
	{
		owner->breakItem(shared_from_this());

		count--;
		if (player != nullptr)
		{
			//player->awardStat(Stats::itemBroke[id], 1);
			if (count == 0 && dynamic_cast<BowItem *>( getItem() ) != nullptr)
			{
				player->removeSelectedItem();
			}
		}
		if (count < 0) count = 0;
		auxValue = 0;
	}
}

void ItemInstance::hurtEnemy(shared_ptr<LivingEntity> mob, shared_ptr<Player> attacker)
{
	//bool used =
	Item::items[id]->hurtEnemy(shared_from_this(), mob, attacker);
}

void ItemInstance::mineBlock(Level *level, int tile, int x, int y, int z, shared_ptr<Player> owner)
{
	//bool used =
	Item::items[id]->mineBlock( shared_from_this(), level, tile, x, y, z, owner);
}

bool ItemInstance::canDestroySpecial(Tile *tile)
{
	return Item::items[id]->canDestroySpecial(tile);
}

bool ItemInstance::interactEnemy(shared_ptr<Player> player, shared_ptr<LivingEntity> mob)
{
	return Item::items[id]->interactEnemy(shared_from_this(), player, mob);
}

shared_ptr<ItemInstance> ItemInstance::copy() const
{
	shared_ptr<ItemInstance> copy = std::make_shared<ItemInstance>(id, count, auxValue);
	if (tag != nullptr)
	{
		copy->tag = static_cast<CompoundTag *>(tag->copy());
	}
	return copy;
}

// 4J Stu - Added this as we need it in the recipe code
ItemInstance *ItemInstance::copy_not_shared() const
{
	ItemInstance *copy = new ItemInstance(id, count, auxValue);
	if (tag != nullptr)
	{
		copy->tag = static_cast<CompoundTag *>(tag->copy());
		if (!copy->tag->equals(tag))
		{
			return copy;
		}
	}
	return copy;
}

// 4J Brought forward from 1.2
static bool itemTagsEqual(CompoundTag *a, CompoundTag *b)
{
	if (a == nullptr || b == nullptr) return a == b;
	vector<Tag *> *aTags = a->getAllTags();
	vector<Tag *> *bTags = b->getAllTags();
	bool equal = aTags->size() == bTags->size();
	for (size_t i = 0; equal && i < aTags->size(); i++)
	{
		Tag *other = b->get((*aTags)[i]->getName());
		if (other == nullptr || !(*aTags)[i]->equals(other)) equal = false;
	}
	delete aTags;
	delete bTags;
	return equal;
}

bool ItemInstance::tagMatches(shared_ptr<ItemInstance> a, shared_ptr<ItemInstance> b)
{
	if (a == nullptr && b == nullptr) return true;
	if (a == nullptr || b == nullptr) return false;

	if (a->tag == nullptr && b->tag != nullptr)
	{
		return false;
	}
	if (a->tag != nullptr && !itemTagsEqual(a->tag, b->tag))
	{
		return false;
	}
	return true;
}

bool ItemInstance::matches(shared_ptr<ItemInstance> a, shared_ptr<ItemInstance> b)
{
	if (a == nullptr && b == nullptr) return true;
	if (a == nullptr || b == nullptr) return false;
	return a->matches(b);
}

bool ItemInstance::matches(shared_ptr<ItemInstance> b)
{
	if (count != b->count) return false;
	if (id != b->id) return false;
	if (auxValue != b->auxValue) return false;
	if (tag == nullptr && b->tag != nullptr)
	{
		return false;
	}
	if (tag != nullptr && !itemTagsEqual(tag, b->tag))
	{
		return false;
	}
	return true;
}

/**
* Checks if this item is the same item as the other one, disregarding the
* 'count' value.
*
* @param b
* @return
*/
bool ItemInstance::sameItem(shared_ptr<ItemInstance> b)
{
	return id == b->id && auxValue == b->auxValue;
}

bool ItemInstance::sameItemWithTags(shared_ptr<ItemInstance> b)
{
	if (id != b->id) return false;
	if (auxValue != b->auxValue) return false;
	if (tag == nullptr && b->tag != nullptr)
	{
		return false;
	}
	if (tag != nullptr && !itemTagsEqual(tag, b->tag))
	{
		return false;
	}
	return true;
}

// 4J Stu - Added this for the one time when we compare with a non-shared pointer
bool ItemInstance::sameItem_not_shared(const ItemInstance *b)
{
	return id == b->id && auxValue == b->auxValue;
}

unsigned int ItemInstance::getUseDescriptionId()
{
	return Item::items[id]->getUseDescriptionId(shared_from_this());
}

unsigned int ItemInstance::getDescriptionId(int iData /*= -1*/)
{
	return Item::items[id]->getDescriptionId(shared_from_this());
}

ItemInstance *ItemInstance::setDescriptionId(unsigned int id)
{
	// 4J Stu - I don't think this function is ever used. It if is, it should probably return shared_from_this()
	assert(false);
	return this;
}

shared_ptr<ItemInstance> ItemInstance::clone(shared_ptr<ItemInstance> item)
{
	return item == nullptr ? nullptr : item->copy();
}

wstring ItemInstance::toString()
{
	//return count + "x" + Item::items[id]->getDescriptionId() + "@" + auxValue;

	std::wostringstream oss;
	// 4J-PB - TODO - temp fix until ore recipe issue is fixed
	if(Item::items[id]==nullptr)
	{
		oss << std::dec << count << L"x" << L" Item::items[id] is nullptr " << L"@" << auxValue;
	}
	else
	{
		oss << std::dec << count << L"x" << Item::items[id]->getDescription(shared_from_this()) << L"@" << auxValue;
	}
	return oss.str();
}

void ItemInstance::inventoryTick(Level *level, shared_ptr<Entity> owner, int slot, bool selected)
{
	if (popTime > 0) popTime--;
	Item::items[id]->inventoryTick(shared_from_this(), level, owner, slot, selected);
}

void ItemInstance::onCraftedBy(Level *level, shared_ptr<Player> player, int craftCount)
{
	// 4J Stu Added for tutorial callback
	player->onCrafted(shared_from_this());

	player->awardStat(
		GenericStats::itemsCrafted(id),
		GenericStats::param_itemsCrafted(id, auxValue, craftCount)
		);

	Item::items[id]->onCraftedBy(shared_from_this(), level, player);
}

bool ItemInstance::equals(shared_ptr<ItemInstance> ii)
{
	return id == ii->id && count == ii->count && auxValue == ii->auxValue;
}

int ItemInstance::getUseDuration()
{
	return getItem()->getUseDuration(shared_from_this());
}

UseAnim ItemInstance::getUseAnimation()
{
	return getItem()->getUseAnimation(shared_from_this());
}

void ItemInstance::releaseUsing(Level *level, shared_ptr<Player> player, int durationLeft)
{
	getItem()->releaseUsing(shared_from_this(), level, player, durationLeft);
}

// 4J Stu - Brought forward these functions for enchanting/game rules
bool ItemInstance::hasTag()
{
	return tag != nullptr;
}

CompoundTag *ItemInstance::getTag()
{
	return tag;
}

ListTag<CompoundTag> *ItemInstance::getEnchantmentTags()
{
	if (tag == nullptr)
	{
		return nullptr;
	}
	return static_cast<ListTag<CompoundTag> *>(tag->get(L"ench"));
}

void ItemInstance::setTag(CompoundTag *tag)
{
	delete this->tag;
	this->tag = tag;
}

wstring ItemInstance::getHoverName()
{
	wstring title = getItem()->getHoverName(shared_from_this());

	if (tag != nullptr && tag->contains(L"display"))
	{
		CompoundTag *display = tag->getCompound(L"display");

		if (display->contains(L"Name"))
		{
			title = display->getString(L"Name");
		}
	}

	return title;
}

void ItemInstance::setHoverName(const wstring &name)
{
	if (tag == nullptr) tag = new CompoundTag();
	if (!tag->contains(L"display")) tag->putCompound(L"display", new CompoundTag());
	tag->getCompound(L"display")->putString(L"Name", name);
}

void ItemInstance::resetHoverName()
{
	if (tag == nullptr) return;
	if (!tag->contains(L"display")) return;
	CompoundTag *display = tag->getCompound(L"display");
	display->remove(L"Name");

	if (display->isEmpty())
	{
		tag->remove(L"display");

		if (tag->isEmpty())
		{
			setTag(nullptr);
		}
	}
}

bool ItemInstance::hasCustomHoverName()
{
	if (tag == nullptr) return false;
	if (!tag->contains(L"display")) return false;
	return tag->getCompound(L"display")->contains(L"Name");
}

vector<wstring> ItemInstance::getHUDText() {
	vector<wstring> lines;
	Item* item = Item::items[id];

	wstring hoverName = getHoverName();
	wstring plainName;
	eMinecraftColour codeColor = eMinecraftColour_NOT_SET;
	bool codeItalic = false;
	for (size_t i = 0; i < hoverName.length(); ++i) {
		if (hoverName[i] == L'§' && i + 1 < hoverName.length()) {
			wchar_t code = towlower(hoverName[i + 1]);
			eMinecraftColour c = app.GetColorFromCode(code);
			if (c != eMinecraftColour_NOT_SET && codeColor == eMinecraftColour_NOT_SET) codeColor = c;
			if (code == L'o') codeItalic = true;
			++i;
			continue;
		}
		plainName += hoverName[i];
	}
	HtmlString title(app.EscapeHTMLString(plainName), getRarity()->color);
	if (hasCustomHoverName() && id != Item::written_book_Id) {
		title.color = eTextColor_RenamedItemTitle;
		if (!(hoverName.length() > 1 && hoverName[0] == L'§' && hoverName[1] == L'r')) title.italics = true;
	}
	if (codeColor != eMinecraftColour_NOT_SET) title.color = codeColor;
	if (codeItalic) title.italics = true;
	lines.push_back(title.ToString());

	if (this->id == Item::potion_Id || this->id == Item::lingering_potion_Id) {
		vector<HtmlString>* effectStrings = new vector<HtmlString>();
		((PotionItem*)Item::items[id])->getEffectsText(shared_from_this(), nullptr, effectStrings);

		for (int i = 0; i < (effectStrings->size() > 3 ? 3 : effectStrings->size()); i++) {
            HtmlString effect = effectStrings->at(i);
            effect.text = app.EscapeHTMLString(effect.text);
            lines.push_back(effect.ToString());
		}

        delete effectStrings;
	} else if (ShulkerBoxTileEntity::isShulkerBoxItem(shared_from_this())) {
		vector<HtmlString> contents;
		item->appendHoverText(shared_from_this(), nullptr, &contents, false);
		if (contents.size() > 3) {
			contents.erase(contents.begin() + 2, contents.end());
			contents.push_back(HtmlString(L"..."));
		}
		for (size_t i = 0; i < contents.size(); i++) {
			contents[i].text = app.EscapeHTMLString(contents[i].text);
			lines.push_back(contents[i].ToString());
		}
	} else if (hasTag()) {
		ListTag<CompoundTag>* list = getEnchantmentTags();
		if (list != nullptr) {
			for (int i = 0; i < (list->size() > 3 ? 3 : list->size()); i++) {
				int type = list->get(i)->getShort((wchar_t*)TAG_ENCH_ID);
				int level = list->get(i)->getShort((wchar_t*)TAG_ENCH_LEVEL);

				Enchantment* enchantment = Enchantment::enchantments[type];
				if (enchantment != nullptr) {
					wchar_t formatted[256];
					swprintf(formatted, 256, L"%ls %ls", app.GetString(enchantment->getDescriptionId()), enchantment->getLevelString(level).c_str());

					lines.push_back(HtmlString(app.EscapeHTMLString(formatted)).ToString());
				}
			}
		}
	}

	return lines;
}

vector<HtmlString> *ItemInstance::getHoverText(shared_ptr<Player> player, bool advanced)
{
	vector<HtmlString> *lines = new vector<HtmlString>();
	Item *item = Item::items[id];

	wstring hoverName = getHoverName();
	HtmlString title = HtmlString(L"");
	title.text = app.EscapeHTMLString(hoverName);
	title.text = app.FormatColoredString(title.text);

	if (hasCustomHoverName() && !(hoverName[0] == L'\u00A7' && hoverName[1] == L'r'))
	{
		title.italics = true;
	}

	if (advanced)
	{
		wstring suffix = L"";

		if (title.text.length() > 0)
		{
			title.text += L" (";
			suffix = L")";
		}

		wchar_t buf[64];
		if (isStackedByData())
			swprintf_s(buf, 64, L"#%04d/%d%s", id, auxValue, suffix.c_str());
		else
			swprintf_s(buf, 64, L"#%04d%s", id, suffix.c_str());
		title.text += buf;
	}
	else if (!hasCustomHoverName() && id == Item::map_Id)
	{
		title.text += L" #" + std::to_wstring(auxValue);
	}

	lines->push_back(title);

	item->appendHoverText(shared_from_this(), player, lines, advanced);

	if (hasTag())
	{
		ListTag<CompoundTag> *list = getEnchantmentTags();
		if (list != nullptr)
		{
			for (int i = 0; i < list->size(); i++)
			{
				int type = list->get(i)->getShort((wchar_t *)TAG_ENCH_ID);
				int level = list->get(i)->getShort((wchar_t *)TAG_ENCH_LEVEL);

				if (Enchantment::enchantments[type] != nullptr)
				{
					wstring unformatted = L"";
					lines->push_back(Enchantment::enchantments[type]->getFullname(level));
				}
			}
		}

		if (tag->contains(L"display"))
		{
			CompoundTag *display = tag->getCompound(L"display");

			if (display->contains(L"color") && advanced)
			{
				wchar_t text[256];
				swprintf(text, 256, L"Color: LOCALISE #%08X", display->getInt(L"color"));
				lines->push_back(HtmlString(text));
			}

			if (display->contains(L"Lore"))
			{
				ListTag<StringTag> *lore = (ListTag<StringTag> *) display->getList(L"Lore");
				if (lore->size() > 0)
				{
					for (int i = 0; i < lore->size(); i++)
					{
						//lines->push_back(ChatFormatting::DARK_PURPLE + "" + ChatFormatting::ITALIC + lore->get(i)->data);
						HtmlString loreString = HtmlString(L"");
						loreString.text = app.EscapeHTMLString(lore->get(i)->data);
						loreString.text = app.EscapeHTMLString(loreString.text);
						lines->push_back(loreString);
					}
				}
			}
		}
	}

	attrAttrModMap *modifiers = getAttributeModifiers();

	if (!modifiers->empty())
	{
		// New line
		lines->emplace_back(L"");

		// Modifier descriptions
		for (auto& modifier : *modifiers)
		{
			// 4J: Moved modifier string building to AttributeModifier
			lines->push_back(modifier.second->getHoverText(modifier.first));
		}
	}

	// Delete modifiers map
	for (auto& it : *modifiers)
	{
		AttributeModifier *modifier = it.second;
		delete modifier;
	}
	delete modifiers;

	if (advanced)
	{
		if (isDamaged())
		{
			wstring damageStr = L"Durability: " + std::to_wstring((getMaxDamage()) - getDamageValue()) + L" / " + std::to_wstring(getMaxDamage());
			lines->push_back(HtmlString(damageStr));
		}
	}

	return lines;
}

// 4J Added
vector<HtmlString> *ItemInstance::getHoverTextOnly(shared_ptr<Player> player, bool advanced)
{
	vector<HtmlString> *lines = new vector<HtmlString>();
	Item *item = Item::items[id];

	item->appendHoverText(shared_from_this(), player, lines, advanced);

	if (hasTag())
	{
		ListTag<CompoundTag> *list = getEnchantmentTags();
		if (list != nullptr)
		{
			for (int i = 0; i < list->size(); i++)
			{
				int type = list->get(i)->getShort((wchar_t *)TAG_ENCH_ID);
				int level = list->get(i)->getShort((wchar_t *)TAG_ENCH_LEVEL);

				if (Enchantment::enchantments[type] != nullptr)
				{
					wstring unformatted = L"";
					lines->push_back(Enchantment::enchantments[type]->getFullname(level));
				}
			}
		}
	}
	return lines;
}

bool ItemInstance::isFoil()
{
	return getItem()->isFoil(shared_from_this());
}

const Rarity *ItemInstance::getRarity()
{
	return getItem()->getRarity(shared_from_this());
}

bool ItemInstance::isEnchantable()
{
	if (!getItem()->isEnchantable(shared_from_this())) return false;
	if (isEnchanted()) return false;
	return true;
}

void ItemInstance::enchant(const Enchantment *enchantment, int level)
{
	if (tag == nullptr) this->setTag(new CompoundTag());
	if (!tag->contains(L"ench")) tag->put(L"ench", new ListTag<CompoundTag>(L"ench"));

	ListTag<CompoundTag> *list = static_cast<ListTag<CompoundTag> *>(tag->get(L"ench"));
	CompoundTag *ench = new CompoundTag();
	ench->putShort((wchar_t *)TAG_ENCH_ID, static_cast<short>(enchantment->id));
	ench->putShort((wchar_t *)TAG_ENCH_LEVEL, static_cast<byte>(level));
	list->add(ench);
}

bool ItemInstance::isEnchanted()
{
	if (tag != nullptr && tag->contains(L"ench")) return true;
	return false;
}

void ItemInstance::addTagElement(wstring name, Tag *tag)
{
	if (this->tag == nullptr)
	{
		setTag(new CompoundTag());
	}
	this->tag->put((wchar_t *)name.c_str(), tag);
}

bool ItemInstance::mayBePlacedInAdventureMode()
{
	return getItem()->mayBePlacedInAdventureMode();
}

bool ItemInstance::isFramed()
{
	return frame != nullptr;
}

void ItemInstance::setFramed(shared_ptr<ItemFrame> frame)
{
	this->frame = frame;
}

shared_ptr<ItemFrame> ItemInstance::getFrame()
{
	return frame;
}

int ItemInstance::getBaseRepairCost()
{
	if (hasTag() && tag->contains(L"RepairCost"))
	{
		return tag->getInt(L"RepairCost");
	}
	else
	{
		return 0;
	}
}

void ItemInstance::setRepairCost(int cost)
{
	if (!hasTag()) tag = new CompoundTag();
	tag->putInt(L"RepairCost", cost);
}

attrAttrModMap *ItemInstance::getAttributeModifiers()
{
	attrAttrModMap *result = nullptr;

	if (hasTag() && tag->contains(L"AttributeModifiers"))
	{
		result = new attrAttrModMap();
		ListTag<CompoundTag> *entries = (ListTag<CompoundTag> *) tag->getList(L"AttributeModifiers");

		for (int i = 0; i < entries->size(); i++)
		{
			CompoundTag *entry = entries->get(i);
			AttributeModifier *attribute = SharedMonsterAttributes::loadAttributeModifier(entry);

			// 4J Not sure why but this is a check that the attribute ID is not empty
			/*if (attribute->getId()->getLeastSignificantBits() != 0 && attribute->getId()->getMostSignificantBits() != 0)
			{*/
			result->insert(std::pair<eATTRIBUTE_ID, AttributeModifier *>(static_cast<eATTRIBUTE_ID>(entry->getInt(L"ID")), attribute));
			/*}*/
		}
	}
	else
	{
		result = getItem()->getDefaultAttributeModifiers();
	}

	return result;
}

void ItemInstance::set4JData(int data)
{
	if(tag == nullptr && data == 0) return;
	if (tag == nullptr) this->setTag(new CompoundTag());

	if (tag->contains(L"4jdata"))
	{
		IntTag *dataTag = static_cast<IntTag *>(tag->get(L"4jdata"));
		dataTag->data = data;
	}
	else if(data != 0)
	{
		tag->put(L"4jdata", new IntTag(L"4jdata",data));
	}
}

int ItemInstance::get4JData()
{
	if(tag == nullptr || !tag->contains(L"4jdata")) return 0;
	else
	{
		IntTag *dataTag = static_cast<IntTag *>(tag->get(L"4jdata"));
		return dataTag->data;
	}
}

int ItemInstance::GetPotionStrength()
{
	if(MACRO_POTION_IS_INSTANTDAMAGE(auxValue) || MACRO_POTION_IS_INSTANTHEALTH(auxValue) )
	{
		// The two instant potions don't have extended versions
		return (auxValue&MASK_LEVEL2)>>5;
	}
	else
	{
		return (auxValue&MASK_LEVEL2EXTENDED)>>5;
	}
}
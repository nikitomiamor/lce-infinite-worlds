#include "stdafx.h"
#include "net.minecraft.world.item.h"
#include "net.minecraft.world.level.tile.h"
#include "Rose.h"
#include "TallGrass2.h"
#include "Recipy.h"
#include "Recipes.h"
#include "ClothDyeRecipes.h"

void ClothDyeRecipes::addRecipes(Recipes *r) 
{
	// recipes for converting cloth to colored cloth using dye
	for (int i = 0; i < 16; i++) 
	{
		r->addShapelessRecipy(new ItemInstance(Tile::wool, 1, ColoredTile::getItemAuxValueForTileData(i)), //
			L"zzg",
			new ItemInstance(Item::dye, 1, i), new ItemInstance(Item::items[Tile::wool_Id], 1, 0),L'D');
		r->addShapedRecipy(new ItemInstance(Tile::stained_hardened_clay, 8, ColoredTile::getItemAuxValueForTileData(i)), //
			L"sssczczg",
			L"###",
			L"#X#",
			L"###",
			L'#', new ItemInstance(Tile::clayHardened),
			L'X', new ItemInstance(Item::dye, 1, i),L'D');

		r->addShapelessRecipy(new ItemInstance(Tile::concrete_powder, 8, ColoredTile::getItemAuxValueForTileData(i)),
			L"zzzzzzzzzg",
			new ItemInstance(Item::dye, 1, i),
			new ItemInstance(Tile::sand, 1, 0), new ItemInstance(Tile::sand, 1, 0), new ItemInstance(Tile::sand, 1, 0), new ItemInstance(Tile::sand, 1, 0),
			new ItemInstance(Tile::gravel), new ItemInstance(Tile::gravel), new ItemInstance(Tile::gravel), new ItemInstance(Tile::gravel),
			L'D');

//#if 0
//		r->addShapedRecipy(new ItemInstance(Tile::stained_glass, 8, ColoredTile::getItemAuxValueForTileData(i)), //
//			L"sssczczg",
//			L"###",
//			L"#X#",
//			L"###",
//			L'#', new ItemInstance(Tile::glass),
//			L'X', new ItemInstance(Item::dye, 1, i), L'D');
//		r->addShapedRecipy(new ItemInstance(Tile::stained_glass_pane, 16, i), //
//			L"ssczg",
//			L"###",
//			L"###",
//			L'#', new ItemInstance(Tile::stained_glass, 1, i), L'D');
//#endif
	}

	// some dye recipes
	r->addShapelessRecipy(new ItemInstance(Item::dye, 1, DyePowderItem::YELLOW),
		L"tg", 
		Tile::flower,L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 1, DyePowderItem::RED),
		L"zg",
		new ItemInstance(Tile::rose, 1, 0),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 1, DyePowderItem::LIGHT_BLUE),
		L"zg",
		new ItemInstance(Tile::rose, 1, 1),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 1, DyePowderItem::MAGENTA),
		L"zg",
		new ItemInstance(Tile::rose, 1, 2),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 1, DyePowderItem::SILVER),
		L"zg",
		new ItemInstance(Tile::rose, 1, 3),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 1, DyePowderItem::RED),
		L"zg",
		new ItemInstance(Tile::rose, 1, 4),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 1, DyePowderItem::ORANGE),
		L"zg",
		new ItemInstance(Tile::rose, 1, 5),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 1, DyePowderItem::SILVER),
		L"zg",
		new ItemInstance(Tile::rose, 1, 6),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 1, DyePowderItem::PINK),
		L"zg",
		new ItemInstance(Tile::rose, 1, 7),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 1, DyePowderItem::SILVER),
		L"zg",
		new ItemInstance(Tile::rose, 1, 8),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 2, DyePowderItem::YELLOW),
		L"zg",
		new ItemInstance(Tile::double_plant, 1, 0),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 2, DyePowderItem::MAGENTA),
		L"zg",
		new ItemInstance(Tile::double_plant, 1, 1),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 2, DyePowderItem::RED),
		L"zg",
		new ItemInstance(Tile::double_plant, 1, 4),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 2, DyePowderItem::PINK),
		L"zg",
		new ItemInstance(Tile::double_plant, 1, 5),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 1, DyePowderItem::RED),
		L"ig",
		Item::beetroot,L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 3, DyePowderItem::WHITE),
		L"ig", 
		Item::bone,L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 2, DyePowderItem::PINK), //
		L"zzg",
		new ItemInstance(Item::dye, 1, DyePowderItem::RED), 
		new ItemInstance(Item::dye, 1, DyePowderItem::WHITE),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 2, DyePowderItem::ORANGE), //
		L"zzg",
		new ItemInstance(Item::dye, 1, DyePowderItem::RED), 
		new ItemInstance(Item::dye, 1, DyePowderItem::YELLOW),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 2, DyePowderItem::LIME), //
		L"zzg",
		new ItemInstance(Item::dye, 1, DyePowderItem::GREEN), 
		new ItemInstance(Item::dye, 1, DyePowderItem::WHITE),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 2, DyePowderItem::GRAY), //
		L"zzg",
		new ItemInstance(Item::dye, 1, DyePowderItem::BLACK), 
		new ItemInstance(Item::dye, 1, DyePowderItem::WHITE),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 2, DyePowderItem::SILVER), //
		L"zzg",
		new ItemInstance(Item::dye, 1, DyePowderItem::GRAY), 
		new ItemInstance(Item::dye, 1, DyePowderItem::WHITE),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 3, DyePowderItem::SILVER), //
		L"zzzg",
		new ItemInstance(Item::dye, 1, DyePowderItem::BLACK), 
		new ItemInstance(Item::dye, 1, DyePowderItem::WHITE), 
		new ItemInstance(Item::dye, 1, DyePowderItem::WHITE),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 2, DyePowderItem::LIGHT_BLUE), //
		L"zzg",
		new ItemInstance(Item::dye, 1, DyePowderItem::BLUE), 
		new ItemInstance(Item::dye, 1, DyePowderItem::WHITE),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 2, DyePowderItem::CYAN), //
		L"zzg",
		new ItemInstance(Item::dye, 1, DyePowderItem::BLUE), 
		new ItemInstance(Item::dye, 1, DyePowderItem::GREEN),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 2, DyePowderItem::PURPLE), //
		L"zzg",
		new ItemInstance(Item::dye, 1, DyePowderItem::BLUE), 
		new ItemInstance(Item::dye, 1, DyePowderItem::RED),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 2, DyePowderItem::MAGENTA), //
		L"zzg",
		new ItemInstance(Item::dye, 1, DyePowderItem::PURPLE), 
		new ItemInstance(Item::dye, 1, DyePowderItem::PINK),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 3, DyePowderItem::MAGENTA), //
		L"zzzg",
		new ItemInstance(Item::dye, 1, DyePowderItem::BLUE), 
		new ItemInstance(Item::dye, 1, DyePowderItem::RED), 
		new ItemInstance(Item::dye, 1, DyePowderItem::PINK),L'D');

	r->addShapelessRecipy(new ItemInstance(Item::dye, 4, DyePowderItem::MAGENTA), //
		L"zzzzg",
		new ItemInstance(Item::dye, 1, DyePowderItem::BLUE), 
		new ItemInstance(Item::dye, 1, DyePowderItem::RED), 
		new ItemInstance(Item::dye, 1, DyePowderItem::RED),
		new ItemInstance(Item::dye, 1, DyePowderItem::WHITE),L'D');




	for (int i = 0; i < 16; i++)
	{
		r->addShapedRecipy(new ItemInstance(Tile::woolCarpet, 3, i),
			L"sczg",
			L"##",
			L'#', new ItemInstance(Tile::wool, 1, i),
			L'D'
			);
	}
}


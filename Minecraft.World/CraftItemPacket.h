#pragma once

using namespace std;

#include "../Minecraft.Client/Common/UI/IUIScene_CraftingMenu.h"
#include "Packet.h"

class CraftItemPacket : public Packet, public enable_shared_from_this<CraftItemPacket>
{
public:
	enum eCraftMode
	{
		eCraftMode_Recipe = 0,
		eCraftMode_BannerPatterns,
		eCraftMode_BannerCopy,
		eCraftMode_Firework,
	};

	static const int MAX_CUSTOM_INGREDIENTS = 9;

	unsigned char mode;
	short uid;

	short findBannerAux;
	vector<char> findPatternIndexs;
	vector<char> findPatternColors;

	vector<char> patternIndexs;
	vector<char> patternColors;

	vector<shared_ptr<ItemInstance> > ingredients;

	int recipe;

	CraftItemPacket();
	~CraftItemPacket();
	CraftItemPacket(int recipe, short uid);
	CraftItemPacket(shared_ptr<ItemInstance> craftingBanner, vector<IUIScene_CraftingMenu::PreviewBannerData>& data, short uid);
	CraftItemPacket(shared_ptr<ItemInstance> copyBanner, short uid);
	CraftItemPacket(const vector<shared_ptr<ItemInstance> >& customIngredients, short uid);

	virtual void handle(PacketListener *listener);
	virtual void read(DataInputStream *dis);
	virtual void write(DataOutputStream *dos);
	virtual int getEstimatedSize();

public:
	static shared_ptr<Packet> create() { return std::make_shared<CraftItemPacket>(); }
	virtual int getId() { return 150; }

private:
	void setFindBanner(shared_ptr<ItemInstance> banner);
	static void writeChars(DataOutputStream *dos, const vector<char>& values);
	static void readChars(DataInputStream *dis, vector<char>& values);
};

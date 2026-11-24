#pragma once

#include "FlatLayerInfo.h"

class FlatGeneratorInfo
{
public:
	static const int SERIALIZATION_VERSION = 2;
	static const int MAX_HEIGHT = 128;
	static const int MAX_LAYERS = 64;
	static const wstring STRUCTURE_VILLAGE;
	static const wstring STRUCTURE_BIOME_SPECIFIC;
	static const wstring STRUCTURE_STRONGHOLD;
	static const wstring STRUCTURE_MINESHAFT;
	static const wstring STRUCTURE_BIOME_DECORATION;
	static const wstring STRUCTURE_LAKE;
	static const wstring STRUCTURE_LAVA_LAKE;
	static const wstring STRUCTURE_DUNGEON;
	static const wstring STRUCTURE_CAVES;
	static const wstring STRUCTURE_RAVINES;
	static const wstring STRUCTURE_OCEAN_MONUMENT;

private:
	vector<FlatLayerInfo> layers;
	unordered_map<wstring, unordered_map<wstring, wstring> > structures;
	int biome;

public:
	FlatGeneratorInfo();

	int getBiome();
	void setBiome(int biome);
	unordered_map<wstring, unordered_map<wstring, wstring> > *getStructures();
	bool hasStructure(const wstring &name);
	void setStructure(const wstring &name, bool enabled);
	wstring getOption(const wstring &name, const wstring &option, const wstring &fallback);
	int getIntOption(const wstring &name, const wstring &option, int fallback);
	void setOption(const wstring &name, const wstring &option, const wstring &value);
	void setIntOption(const wstring &name, const wstring &option, int value);
	vector<FlatLayerInfo> *getLayers();
	int getTotalHeight();
	void updateLayers();
	void addLayerOnTop(int height, int id, int data = 0);
	void clear();
	wstring toString();

private:
	static bool parseLayer(const wstring &input, FlatLayerInfo &out);

public:
	static FlatGeneratorInfo fromValue(const wstring &input);
	static FlatGeneratorInfo getDefault();
};

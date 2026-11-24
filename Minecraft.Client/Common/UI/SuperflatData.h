#pragma once

#include "../../../Minecraft.World/FlatGeneratorInfo.h"

class ItemInstance;

namespace SuperflatData
{
	enum EParamKind
	{
		eParam_Toggle,
		eParam_SizeSlider,
		eParam_DistanceSlider,
		eParam_ChanceSlider,
		eParam_CountSlider,
		eParam_SeparationSlider,
	};

	struct Param
	{
		EParamKind kind;
		const wchar_t *name;
		const wchar_t *description;
		const wchar_t *structure;
		const wchar_t *option;
		int minValue;
		int maxValue;
		int defaultValue;
	};

	struct CustomPreset
	{
		wstring name;
		wstring value;
	};

	int GetParamCount();
	const Param &GetParam(int index);
	int GetParamParent(int index);
	int ReadParamValue(FlatGeneratorInfo &info, int index);
	void WriteParamValue(FlatGeneratorInfo &info, int index, int value);
	wstring GetParamLabel(int index, int value);

	int GetBiomeCount();
	int GetBiomeId(int index);
	const wchar_t *GetBiomeName(int index);
	int GetBiomeIndex(int biomeId);
	const wchar_t *GetBiomeDescription(int index);
	shared_ptr<ItemInstance> GetBiomeIcon(int index);
	shared_ptr<ItemInstance> GetBlockIcon(int id, int data);
	wstring GetBlockDescription(int id, int data);
	shared_ptr<ItemInstance> GetPresetIcon(int index);

	int GetPresetCount();
	const wchar_t *GetPresetName(int index);
	FlatGeneratorInfo MakePreset(int index);

	int GetBlockCount();
	int GetBlockId(int index);
	int GetBlockData(int index);
	int FindBlock(int id, int data);
	wstring GetBlockName(int id, int data);
	wstring GetLayerLabel(FlatLayerInfo &layer);

	vector<CustomPreset> &GetCustomPresets();
	void LoadCustomPresets();
	void SaveCustomPresets();

	wstring GetDefaultOptions();
	wstring Describe(FlatGeneratorInfo &info);
}

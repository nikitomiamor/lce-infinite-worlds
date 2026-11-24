#pragma once
#include "Biome.h"

class TheEndBiome : public Biome
{
public:
    TheEndBiome(int id);
	virtual bool getBiomeFogColor(float td, float &r, float &g, float &b);
	virtual bool isNatural();

	// 4J Stu - Don't need override
	//virtual int getSkyColor(float temp);
};
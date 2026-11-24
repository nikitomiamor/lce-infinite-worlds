#pragma once
#include "Biome.h"

class HellBiome : public Biome
{
public:
    HellBiome(int id);
    virtual int getSkyColor(float temp);
    virtual bool getBiomeFogColor(float td, float &r, float &g, float &b);
    virtual bool isFoggy();
    virtual bool isNatural();
};
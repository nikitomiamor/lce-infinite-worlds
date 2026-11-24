#include "stdafx.h"
#include "com.mojang.nbt.h"
#include "net.minecraft.world.level.tile.h"
#include "net.minecraft.world.phys.h"
#include "net.minecraft.world.level.h"
#include "net.minecraft.world.damagesource.h"
#include "WaterAnimal.h"



WaterAnimal::WaterAnimal(Level *level) : PathfinderMob( level )
{
	// 4J Stu - This function call had to be moved here from the Entity ctor to ensure that
	// the derived version of the function is called

	// This should only be called for the most derive classes
	//this->defineSynchedData();
}

bool WaterAnimal::isWaterMob()
{
	return true; //prevent drowning
}

bool WaterAnimal::canSpawn()
{
	int bx = Mth::floor(x);
	int by = Mth::floor(y);
	int bz = Mth::floor(z);
	int top = by;
	while (top < Level::maxBuildHeight - 1 && level->getMaterial(bx, top + 1, bz) == Material::water)
	{
		top++;
	}
	int target = top - (1 + random->nextInt(4));
	if (by < target)
	{
		setPos(x, target, z);
	}

	AABBList *cubes = level->getCubes(shared_from_this(), bb, true);
	bool blocked = cubes != nullptr && !cubes->empty();
	return !blocked && level->containsMaterial(bb, Material::water) && level->isUnobstructed(bb);
}

int WaterAnimal::getAmbientSoundInterval()
{
	return 20 * 6;
}

bool WaterAnimal::removeWhenFarAway()
{
	return true;
}

int WaterAnimal::getExperienceReward(shared_ptr<Player> killedBy)
{
	return 1 + level->random->nextInt(3);
}

void WaterAnimal::baseTick()
{
	int airSupply = getAirSupply();

	PathfinderMob::baseTick(); // this modified the airsupply

	if (isAlive() && !isInWater())
	{
		setAirSupply(--airSupply);
		if (getAirSupply() == -20)
		{
			setAirSupply(0);
			hurt(DamageSource::drown, 2);
		}
	}
	else
	{
		setAirSupply(TOTAL_AIR_SUPPLY);
	}
}
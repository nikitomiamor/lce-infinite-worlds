#pragma once
#include "Feature.h"

class EndGatewayFeature : public Feature
{
private:
	int portalNumber;

public:
	EndGatewayFeature(int portalNumber = 0) : portalNumber(portalNumber) {}
	virtual bool place(Level *level, Random *random, int x, int y, int z);
};

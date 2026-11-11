#pragma once
using namespace std;

#include "Packet.h"

class MoveVehiclePacket : public Packet, public enable_shared_from_this<MoveVehiclePacket>
{
public:
	double x, y, z;
	float yRot, xRot;

	MoveVehiclePacket();
	MoveVehiclePacket(double x, double y, double z, float yRot, float xRot);

	virtual void read(DataInputStream *dis);
	virtual void write(DataOutputStream *dos);
	virtual void handle(PacketListener *listener);
	virtual int getEstimatedSize();

	static shared_ptr<Packet> create() { return std::make_shared<MoveVehiclePacket>(); }
	virtual int getId() { return 168; }
};

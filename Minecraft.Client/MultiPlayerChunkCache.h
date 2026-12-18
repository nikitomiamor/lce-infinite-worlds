#pragma once
#include "../Minecraft.World/net.minecraft.world.level.h"
#include "../Minecraft.World/net.minecraft.world.level.chunk.h"
#include "../Minecraft.World/RandomLevelSource.h"

using namespace std;
class ServerChunkCache;

// 4J - various alterations here to make this thread safe, and operate as a fixed sized cache
class MultiPlayerChunkCache : public ChunkSource
{
	friend class LevelRenderer;
private:
	LevelChunk *emptyChunk;
	LevelChunk *waterChunk;

	vector<LevelChunk *> loadedChunkList;

	LevelChunkGrid *cache;		// 4J - was a flat XZSIZE * XZSIZE array, now sparse so the world can be (effectively) infinite
	// 4J - added for multithreaded support
	CRITICAL_SECTION m_csLoadCreate;
	// 4J - size of cache is defined by size of one side - must be even
	int XZSIZE;
	int XZOFFSET;
	SparseChunkGrid<bool> *hasData;

	// 4J added - chunks the server has told us are no longer visible. Once they are far enough from every local player they are
	// taken out of the cache, and deleted a while later (other threads, e.g. chunk rebuilds, may still be reading them briefly).
	unordered_map<int64_t, LevelChunk *> m_droppedChunks;
	struct GraveyardEntry { LevelChunk *chunk; int64_t time; };
	deque<GraveyardEntry> m_graveyard;
	int64_t m_lastFreeCheck;
	static const int KEEP_RADIUS_CHUNKS = 20;			// dropped chunks closer than this to a local player are kept (render distance is up to 18)
	static const int64_t GRAVEYARD_DELAY_MS = 30000;
	static int64_t chunkKey(int x, int z) { return ( static_cast<int64_t>(x) << 32 ) | static_cast<uint32_t>(z); }
	void freeFarDroppedChunks(int64_t now);

	Level *level;

public:
	MultiPlayerChunkCache(Level *level);
	~MultiPlayerChunkCache();
	virtual bool hasChunk(int x, int z);
	virtual bool reallyHasChunk(int x, int z);
	virtual void drop(int x, int z);
	virtual LevelChunk *create(int x, int z);
	virtual LevelChunk *getChunk(int x, int z);
	virtual bool save(bool force, ProgressListener *progressListener);
	virtual bool tick();
	virtual bool shouldSave();
	virtual void postProcess(ChunkSource *parent, int x, int z);
	virtual wstring gatherStats();
	virtual vector<Biome::MobSpawnerData *> *getMobsAt(MobCategory *mobCategory, int x, int y, int z);
	virtual TilePos *findNearestMapFeature(Level *level, const wstring &featureName, int x, int y, int z);
	virtual void recreateLogicStructuresForChunk(int chunkX, int chunkZ);
	virtual void dataReceived(int x, int z);	// 4J added

	virtual LevelChunkGrid *getCache() { return cache; }		// 4J added
};
#pragma once
#include "../Minecraft.World/net.minecraft.world.level.h"
#include "../Minecraft.World/File.h"
#include "../Minecraft.World/net.minecraft.world.level.storage.h"
#include "../Minecraft.World/JavaIntHash.h"
#include "../Minecraft.World/RandomLevelSource.h"
#include "../Minecraft.World/C4JThread.h"
using namespace std;
class ServerLevel;

class ServerChunkCache : public ChunkSource
{

private:
//	unordered_set<int,IntKeyHash, IntKeyEq> toDrop;
private:
	LevelChunk *emptyChunk;
    ChunkSource *source;
    ChunkStorage *storage;
public:
	bool autoCreate;
private:
	LevelChunkGrid *cache;				// 4J - was a flat XZSIZE * XZSIZE array, now sparse so the world can be (effectively) infinite
    vector<LevelChunk *> m_loadedChunkList;
    ServerLevel *level;

#ifdef _LARGE_WORLDS
	deque<LevelChunk *> m_toDrop;
	LevelChunkGrid *m_unloadedCache;

	// Chunks that have been unloaded (saved, and moved to m_unloadedCache), in the order they were unloaded. Once one has been
	// unloaded for UNLOADED_FREE_DELAY_MS, and no client-side chunk is sharing its data, it is deleted for real so that memory
	// doesn't keep growing as the world is explored. It is loaded back from the save if it is needed again.
	struct UnloadedEntry { LevelChunk *chunk; int x; int z; int64_t time; };
	deque<UnloadedEntry> m_unloadedQueue;
	static const int64_t UNLOADED_FREE_DELAY_MS = 30000;
	static const int MAX_FREES_PER_TICK = 64;
	void freeOldUnloadedChunks();
#endif

	// 4J - added for multithreaded support
	CRITICAL_SECTION m_csLoadCreate;
	// 4J - size of cache is defined by size of one side - must be even
	int XZSIZE;
	int XZOFFSET;

public:
	ServerChunkCache(ServerLevel *level, ChunkStorage *storage, ChunkSource *source);
	virtual ~ServerChunkCache();
    virtual bool hasChunk(int x, int z);
	vector<LevelChunk *> *getLoadedChunkList();
    void drop(int x, int z);
	void dropAll();
    virtual LevelChunk *create(int x, int z);
	LevelChunk *create(int x, int z, bool asyncPostProcess );	// 4J added
    virtual LevelChunk *getChunk(int x, int z);
#ifdef _LARGE_WORLDS	
	LevelChunk *getChunkLoadedOrUnloaded(int x, int z);		// 4J added
	void overwriteLevelChunkFromSource(int x, int z);			// 4J MGH added, for expanding worlds, to kill any player changes and reset the chunk
	void overwriteHellLevelChunkFromSource(int x, int z, int minVal, int maxVal);			// 4J MGH added, for expanding worlds, to reset the outer tiles in the chunk
	void updateOverwriteHellChunk(LevelChunk* origChunk, LevelChunk* playerChunk, int xMin, int xMax, int zMin, int zMax);

#endif
	virtual LevelChunkGrid *getCache() { return cache; }		// 4J added

	// 4J added - held while a client-side chunk starts sharing data with a server chunk (or reads its unloaded data), and while
	// the server deletes unloaded chunks, so that a chunk can't be deleted while it is being shared
	static CRITICAL_SECTION s_csChunkSharing;
	// 4J added - bumped whenever a server chunk cache is destroyed (deleting all its chunks). Client chunks only release their share
	// on a server chunk if this hasn't changed since they took it, so they never touch a server chunk that has already been deleted.
	static volatile LONG s_shareGeneration;
#ifdef MINECRAFT_SERVER_BUILD
	void regenerateChunk(int x, int z);
#endif

	// 4J-JEV Added; Remove chunk from the toDrop queue.
#ifdef _LARGE_WORLDS	
	void dontDrop(int x, int z); 
#endif

private:
	 LevelChunk *load(int x, int z);
    void saveEntities(LevelChunk *levelChunk);
    void save(LevelChunk *levelChunk);

	void updatePostProcessFlag(short flag, int x, int z, int xo, int zo, LevelChunk *lc);	// 4J added
	void updatePostProcessFlags(int x, int z);								// 4J added
	void flagPostProcessComplete(short flag, int x, int z);					// 4J added
public:
	virtual void postProcess(ChunkSource *parent, int x, int z);


private:
#ifdef _LARGE_WORLDS
	static const int MAX_SAVES = 20;
#else
	// 4J Stu - Was 24, but lowering it drastically so that we can trickle save chunks
	static const int MAX_SAVES = 1;
#endif

public:
	virtual bool saveAllEntities();
	virtual bool save(bool force, ProgressListener *progressListener);
    virtual bool tick();
    virtual bool shouldSave();
    virtual wstring gatherStats();

	virtual vector<Biome::MobSpawnerData *> *getMobsAt(MobCategory *mobCategory, int x, int y, int z);
	virtual TilePos *findNearestMapFeature(Level *level, const wstring &featureName, int x, int y, int z);
	virtual void recreateLogicStructuresForChunk(int chunkX, int chunkZ);

private:
	typedef struct _SaveThreadData
	{
		ServerChunkCache *cache;
		LevelChunk *chunkToSave;
		bool saveEntities;
		bool useSharedThreadStorage;
		C4JThread::Event *notificationEvent;
		C4JThread::Event *wakeEvent; // This is a handle to the one fired by the producer thread
	} SaveThreadData;

public:
	static int runSaveThreadProc(LPVOID lpParam);
};

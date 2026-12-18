#include "stdafx.h"
#include "MultiPlayerChunkCache.h"
#include "ServerChunkCache.h"
#include "../Minecraft.World/net.minecraft.world.level.chunk.h"
#include "../Minecraft.World/net.minecraft.world.level.dimension.h"
#include "../Minecraft.World/Arrays.h"
#include "../Minecraft.World/StringHelpers.h"
#include "MinecraftServer.h"
#include "ServerLevel.h"
#include "../Minecraft.World/Tile.h"
#include "../Minecraft.World/WaterLevelChunk.h"
#include "../Minecraft.World/Mth.h"
#include "MultiplayerLocalPlayer.h"

MultiPlayerChunkCache::MultiPlayerChunkCache(Level *level)
{
	XZSIZE = level->dimension->getXZSize(); // 4J Added
	XZOFFSET = XZSIZE/2; // 4J Added
	m_XZSize = XZSIZE;
	hasData = new SparseChunkGrid<bool>();
	m_lastFreeCheck = 0;

	emptyChunk = new EmptyLevelChunk(level, byteArray(16 * 16 * Level::maxBuildHeight), 0, 0);

	// For normal world dimension, create a chunk that can be used to create the illusion of infinite water at the edge of the world
	if( level->dimension->id == 0 )
	{
		byteArray bytes = byteArray(16 * 16 * 128);

		// Superflat.... make grass, not water...
		if(level->getLevelData()->getGenerator() == LevelType::lvl_flat)
		{
			for( int x = 0; x < 16; x++ )
				for( int y = 0; y < 128; y++ )
					for( int z = 0; z < 16; z++ )
					{
						unsigned char tileId = 0;
						if( y == 3 ) tileId = Tile::grass_Id;
						else if( y <= 2 ) tileId = Tile::dirt_Id;

						bytes[x << 11 | z << 7 | y] = tileId;
					}
		}
		else
		{
			for( int x = 0; x < 16; x++ )
				for( int y = 0; y < 128; y++ )
					for( int z = 0; z < 16; z++ )
					{
						unsigned char tileId = 0;
						if( y <= ( level->getSeaLevel() - 10 ) ) tileId = Tile::stone_Id;
						else if( y < level->getSeaLevel() ) tileId = Tile::water_Id;

						bytes[x << 11 | z << 7 | y] = tileId;
					}
		}

		waterChunk = new WaterLevelChunk(level, bytes, 0, 0);

		delete[] bytes.data;

		if(level->getLevelData()->getGenerator() == LevelType::lvl_flat)
		{
			for( int x = 0; x < 16; x++ )
				for( int y = 0; y < 128; y++ )
					for( int z = 0; z < 16; z++ )
					{
						if( y >= 3 )
						{
							static_cast<WaterLevelChunk *>(waterChunk)->setLevelChunkBrightness(LightLayer::Sky,x,y,z,15);
						}
					}
		}
		else
		{
			for( int x = 0; x < 16; x++ )
				for( int y = 0; y < 128; y++ )
					for( int z = 0; z < 16; z++ )
					{
						if( y >= ( level->getSeaLevel() - 1 ) )
						{
							static_cast<WaterLevelChunk *>(waterChunk)->setLevelChunkBrightness(LightLayer::Sky,x,y,z,15);
						}
						else
						{
							static_cast<WaterLevelChunk *>(waterChunk)->setLevelChunkBrightness(LightLayer::Sky,x,y,z,2);
						}
					}
		}
	}
	else
	{
		waterChunk = nullptr;
	}

	this->level = level;

	this->cache = new LevelChunkGrid();
	InitializeCriticalSectionAndSpinCount(&m_csLoadCreate,4000);
}

MultiPlayerChunkCache::~MultiPlayerChunkCache()
{
	delete emptyChunk;
	delete waterChunk;
	delete cache;
	delete hasData;

    for (auto& it : loadedChunkList)
    {
		if ( it )
        	delete it;
    }
	for (auto& it : m_graveyard)
	{
		delete it.chunk;
	}

    DeleteCriticalSection(&m_csLoadCreate);
}


bool MultiPlayerChunkCache::hasChunk(int x, int z)
{
	// This cache always claims to have chunks, although it might actually just return empty data if it doesn't have anything
	return true;
}

// 4J  added - find out if we actually really do have a chunk in our cache
bool MultiPlayerChunkCache::reallyHasChunk(int x, int z)
{
	int ix = x + XZOFFSET;
	int iz = z + XZOFFSET;
	// Check we're in range of the stored level - if we aren't, then consider that we do have that chunk as we'll be able to use the water chunk there
	if( ( ix < 0 ) || ( ix >= XZSIZE ) ) return true;
	if( ( iz < 0 ) || ( iz >= XZSIZE ) ) return true;

	LevelChunk *chunk = cache->get(x, z);
	if( chunk == nullptr )
	{
		return false;
	}
	return hasData->get(x, z);
}

void MultiPlayerChunkCache::drop(const int x, const int z)
{
	const int ix = x + XZOFFSET;
	const int iz = z + XZOFFSET;
	if ((ix < 0) || (ix >= XZSIZE)) return;
	if ((iz < 0) || (iz >= XZSIZE)) return;
	LevelChunk* chunk = cache->get(x, z);

	if (chunk != nullptr && !chunk->isEmpty())
	{
		// Drop entities in the chunks, especially for the case when a player is dead
		// as they will not get the RemoveEntity packet if an entity is removed.
		// Don't delete tile entities, as they won't get recreated unless they've got
		// update packets. Tile entities are created on the client by the chunk rebuild.
		chunk->unload(false);

		// Keep chunk in cache with structural data intact.
		chunk->loaded = true;

		// 4J added - it can be freed once no local player is near it any more (see freeFarDroppedChunks)
		EnterCriticalSection(&m_csLoadCreate);
		m_droppedChunks[chunkKey(x, z)] = chunk;
		LeaveCriticalSection(&m_csLoadCreate);
	}
}

LevelChunk *MultiPlayerChunkCache::create(int x, int z)
{
	int ix = x + XZOFFSET;
	int iz = z + XZOFFSET;
	// Check we're in range of the stored level
	if( ( ix < 0 ) || ( ix >= XZSIZE ) ) return ( waterChunk ? waterChunk : emptyChunk );
	if( ( iz < 0 ) || ( iz >= XZSIZE ) ) return ( waterChunk ? waterChunk : emptyChunk );
	LevelChunk **cacheSlot = cache->slot(x, z);
	if( cacheSlot == nullptr ) return ( waterChunk ? waterChunk : emptyChunk );

	// 4J added - visible again, so no longer a candidate for freeing
	EnterCriticalSection(&m_csLoadCreate);
	m_droppedChunks.erase(chunkKey(x, z));
	LeaveCriticalSection(&m_csLoadCreate);

	LevelChunk *chunk = *cacheSlot;
	LevelChunk *lastChunk = chunk;

	if( chunk == nullptr )
	{
		EnterCriticalSection(&m_csLoadCreate);

		//LevelChunk *chunk;
		if( g_NetworkManager.IsHost() )		// force here to disable sharing of data
		{
			// 4J-JEV: We are about to use shared data, abort if the server is stopped and the data is deleted.
			if (MinecraftServer::getInstance()->serverHalted()) return nullptr;

			// If we're the host, then don't create the chunk, share data from the server's copy
			// 4J added - hold the sharing lock so the server can't free this chunk before our new chunk has taken its share on it
			EnterCriticalSection(&ServerChunkCache::s_csChunkSharing);
#ifdef _LARGE_WORLDS
			LevelChunk *serverChunk = MinecraftServer::getInstance()->getLevel(level->dimension->id)->cache->getChunkLoadedOrUnloaded(x,z);
#else
			LevelChunk *serverChunk = MinecraftServer::getInstance()->getLevel(level->dimension->id)->cache->getChunk(x,z);
#endif
			chunk = new LevelChunk(level, x, z, serverChunk);
			LeaveCriticalSection(&ServerChunkCache::s_csChunkSharing);
			// Let renderer know that this chunk has been created - it might have made render data from the EmptyChunk if it got to a chunk before the server sent it
			level->setTilesDirty( x * 16 , 0 , z * 16 , x * 16 + 15, 127, z * 16 + 15);
			hasData->set(x, z, true);
		}
		else
		{
			// Passing an empty array into the LevelChunk ctor, which it now detects and sets up the chunk as compressed & empty
			byteArray bytes;

			chunk = new LevelChunk(level, bytes, x, z);

			// 4J - changed to use new methods for lighting
			chunk->setSkyLightDataAllBright();
			//			Arrays::fill(chunk->skyLight->data, (byte) 255);
		}

		chunk->loaded = true;

		LeaveCriticalSection(&m_csLoadCreate);

#if ( defined _WIN64 || defined __LP64__ )
		if( InterlockedCompareExchangeRelease64((LONG64 *)cacheSlot,(LONG64)chunk,(LONG64)lastChunk) == (LONG64)lastChunk )
#else
		if( InterlockedCompareExchangeRelease((LONG *)cacheSlot,(LONG)chunk,(LONG)lastChunk) == (LONG)lastChunk )
#endif // _DURANGO
		{
			// If we're sharing with the server, we'll need to calculate our heightmap now, which isn't shared. If we aren't sharing with the server,
			// then this will be calculated when the chunk data arrives.
			if( g_NetworkManager.IsHost() )
			{
				chunk->recalcHeightmapOnly();
			}

			// Successfully updated the cache
			EnterCriticalSection(&m_csLoadCreate);
			loadedChunkList.push_back(chunk);
			LeaveCriticalSection(&m_csLoadCreate);
		}
		else
		{
			// Something else must have updated the cache. Return that chunk and discard this one. This really shouldn't be happening
			// in multiplayer
			delete chunk;
			return *cacheSlot;
		}

	}
	else
	{
		chunk->load();
	}

	return chunk;
}

LevelChunk *MultiPlayerChunkCache::getChunk(int x, int z)
{
	int ix = x + XZOFFSET;
	int iz = z + XZOFFSET;
	// Check we're in range of the stored level
	if( ( ix < 0 ) || ( ix >= XZSIZE ) ) return ( waterChunk ? waterChunk : emptyChunk );
	if( ( iz < 0 ) || ( iz >= XZSIZE ) ) return ( waterChunk ? waterChunk : emptyChunk );

	LevelChunk *chunk = cache->get(x, z);
	if( chunk == nullptr )
	{
		return emptyChunk;
	}
	else
	{
		return chunk;
	}
}

bool MultiPlayerChunkCache::save(bool force, ProgressListener *progressListener)
{
	return true;
}

bool MultiPlayerChunkCache::tick()
{
	// 4J added - free chunks that are no longer visible and that are far from every local player, so memory doesn't keep growing
	// as the world is explored
	int64_t now = System::currentTimeMillis();
	if( ( now - m_lastFreeCheck ) >= 1000 )
	{
		m_lastFreeCheck = now;
		freeFarDroppedChunks(now);
	}

	while( !m_graveyard.empty() && ( now - m_graveyard.front().time ) >= GRAVEYARD_DELAY_MS )
	{
		delete m_graveyard.front().chunk;
		m_graveyard.pop_front();
	}
	return false;
}

void MultiPlayerChunkCache::freeFarDroppedChunks(int64_t now)
{
	Minecraft *minecraft = Minecraft::GetInstance();

	EnterCriticalSection(&m_csLoadCreate);
	if( m_droppedChunks.empty() )
	{
		LeaveCriticalSection(&m_csLoadCreate);
		return;
	}

	// Where the local players in this level are, in chunks
	int playerX[XUSER_MAX_COUNT];
	int playerZ[XUSER_MAX_COUNT];
	int playerCount = 0;
	for( int i = 0; i < XUSER_MAX_COUNT; i++ )
	{
		shared_ptr<MultiplayerLocalPlayer> player = minecraft->localplayers[i];
		if( player == nullptr || player->level != level ) continue;
		playerX[playerCount] = Mth::floor(player->x) >> 4;
		playerZ[playerCount] = Mth::floor(player->z) >> 4;
		playerCount++;
	}

	for( auto it = m_droppedChunks.begin(); it != m_droppedChunks.end(); )
	{
		LevelChunk *chunk = it->second;
		int cx = chunk->x;
		int cz = chunk->z;

		bool nearPlayer = false;
		for( int i = 0; i < playerCount; i++ )
		{
			if( abs(cx - playerX[i]) <= KEEP_RADIUS_CHUNKS && abs(cz - playerZ[i]) <= KEEP_RADIUS_CHUNKS )
			{
				nearPlayer = true;
				break;
			}
		}
		if( nearPlayer )
		{
			++it;
			continue;
		}

		LevelChunk **cacheSlot = cache->slot(cx, cz);
		if( cacheSlot != nullptr && InterlockedCompareExchangePointer( reinterpret_cast<PVOID volatile *>(cacheSlot), nullptr, chunk ) == chunk )
		{
			hasData->set(cx, cz, false);
			auto listIt = find(loadedChunkList.begin(), loadedChunkList.end(), chunk);
			if( listIt != loadedChunkList.end() ) loadedChunkList.erase(listIt);
			GraveyardEntry entry = { chunk, now };
			m_graveyard.push_back(entry);
		}
		it = m_droppedChunks.erase(it);
	}
	LeaveCriticalSection(&m_csLoadCreate);
}

bool MultiPlayerChunkCache::shouldSave()
{
	return false;
}

void MultiPlayerChunkCache::postProcess(ChunkSource *parent, int x, int z)
{
}

vector<Biome::MobSpawnerData *> *MultiPlayerChunkCache::getMobsAt(MobCategory *mobCategory, int x, int y, int z)
{
	return nullptr;
}

TilePos *MultiPlayerChunkCache::findNearestMapFeature(Level *level, const wstring &featureName, int x, int y, int z)
{
	return nullptr;
}

void MultiPlayerChunkCache::recreateLogicStructuresForChunk(int chunkX, int chunkZ)
{
}

wstring MultiPlayerChunkCache::gatherStats()
{
	EnterCriticalSection(&m_csLoadCreate);
	int size = static_cast<int>(loadedChunkList.size());
	LeaveCriticalSection(&m_csLoadCreate);
	return L"MultiplayerChunkCache: " + std::to_wstring(size);

}

void MultiPlayerChunkCache::dataReceived(int x, int z)
{
	int ix = x + XZOFFSET;
	int iz = z + XZOFFSET;
	// Check we're in range of the stored level
	if( ( ix < 0 ) || ( ix >= XZSIZE ) ) return;
	if( ( iz < 0 ) || ( iz >= XZSIZE ) ) return;
	hasData->set(x, z, true);
}
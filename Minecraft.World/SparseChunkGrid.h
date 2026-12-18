#pragma once

class LevelChunk;

// Sparse replacement for the flat XZSIZE * XZSIZE arrays that the chunk caches used to allocate up front. Storage is a three
// level tree (top table -> mid nodes -> leaves of 32x32 entries), and nodes are only allocated where something has been stored,
// so memory depends on how much of the world has been visited rather than on the size of the world.
//
// Reads are lock free, as they were with the flat arrays: nodes are created with a compare-exchange and are never freed until
// the grid is destroyed. Entries themselves are plain values; slot() gives the address of an entry so callers can keep using
// InterlockedCompareExchange on it as before.
//
// Covers SIDE x SIDE entries, centred on 0,0 (524288 chunks, so +/- 4194304 blocks each way).
template <typename T>
class SparseChunkGrid
{
public:
	static const int LEAF_BITS	= 5;
	static const int MID_BITS	= 6;
	static const int TOP_BITS	= 8;
	static const int LEAF_SIDE	= 1 << LEAF_BITS;
	static const int MID_SIDE	= 1 << MID_BITS;
	static const int TOP_SIDE	= 1 << TOP_BITS;
	static const int SIDE		= 1 << ( LEAF_BITS + MID_BITS + TOP_BITS );
	static const int HALF		= SIDE / 2;

private:
	struct Leaf { T entries[LEAF_SIDE * LEAF_SIDE]; };
	struct Mid	{ Leaf * volatile leaves[MID_SIDE * MID_SIDE]; };

	Mid * volatile *top;

	template <typename N> static N *getOrCreate(N * volatile *slotPtr)
	{
		N *node = *slotPtr;
		if( node != nullptr ) return node;
		N *created = new N();		// value-initialised, so all entries / child pointers start as zero
		N *previous = static_cast<N *>( InterlockedCompareExchangePointer( reinterpret_cast<PVOID volatile *>(slotPtr), created, nullptr ) );
		if( previous != nullptr )
		{
			// Another thread got there first
			delete created;
			return previous;
		}
		return created;
	}

	static bool toGrid(int x, int z, unsigned int &ux, unsigned int &uz)
	{
		ux = static_cast<unsigned int>( x + HALF );
		uz = static_cast<unsigned int>( z + HALF );
		return ( ux < static_cast<unsigned int>(SIDE) ) && ( uz < static_cast<unsigned int>(SIDE) );
	}

	static int topIndex(unsigned int ux, unsigned int uz)	{ return ( ux >> ( LEAF_BITS + MID_BITS ) ) * TOP_SIDE + ( uz >> ( LEAF_BITS + MID_BITS ) ); }
	static int midIndex(unsigned int ux, unsigned int uz)	{ return ( ( ux >> LEAF_BITS ) & ( MID_SIDE - 1 ) ) * MID_SIDE + ( ( uz >> LEAF_BITS ) & ( MID_SIDE - 1 ) ); }
	static int leafIndex(unsigned int ux, unsigned int uz)	{ return ( ux & ( LEAF_SIDE - 1 ) ) * LEAF_SIDE + ( uz & ( LEAF_SIDE - 1 ) ); }

	// Not copyable
	SparseChunkGrid(const SparseChunkGrid &);
	SparseChunkGrid &operator=(const SparseChunkGrid &);

public:
	SparseChunkGrid()
	{
		top = new Mid * volatile[TOP_SIDE * TOP_SIDE];
		for( int i = 0; i < TOP_SIDE * TOP_SIDE; i++ ) top[i] = nullptr;
	}

	~SparseChunkGrid()
	{
		for( int i = 0; i < TOP_SIDE * TOP_SIDE; i++ )
		{
			Mid *mid = top[i];
			if( mid == nullptr ) continue;
			for( int j = 0; j < MID_SIDE * MID_SIDE; j++ ) delete mid->leaves[j];
			delete mid;
		}
		delete [] top;
	}

	static bool inRange(int x, int z)
	{
		unsigned int ux, uz;
		return toGrid(x, z, ux, uz);
	}

	// Returns the entry, or zero if nothing has been stored there (or it's out of range)
	T get(int x, int z) const
	{
		unsigned int ux, uz;
		if( !toGrid(x, z, ux, uz) ) return T();
		Mid *mid = top[topIndex(ux, uz)];
		if( mid == nullptr ) return T();
		Leaf *leaf = mid->leaves[midIndex(ux, uz)];
		if( leaf == nullptr ) return T();
		return leaf->entries[leafIndex(ux, uz)];
	}

	// Address of the entry, allocating nodes as required. nullptr if out of range.
	T *slot(int x, int z)
	{
		unsigned int ux, uz;
		if( !toGrid(x, z, ux, uz) ) return nullptr;
		Mid *mid = getOrCreate( &top[topIndex(ux, uz)] );
		Leaf *leaf = getOrCreate( &mid->leaves[midIndex(ux, uz)] );
		return &leaf->entries[leafIndex(ux, uz)];
	}

	void set(int x, int z, T value)
	{
		if( value == T() )
		{
			// Clearing - don't allocate nodes just to store zero
			unsigned int ux, uz;
			if( !toGrid(x, z, ux, uz) ) return;
			Mid *mid = top[topIndex(ux, uz)];
			if( mid == nullptr ) return;
			Leaf *leaf = mid->leaves[midIndex(ux, uz)];
			if( leaf == nullptr ) return;
			leaf->entries[leafIndex(ux, uz)] = value;
			return;
		}
		T *s = slot(x, z);
		if( s != nullptr ) *s = value;
	}

	// Calls f(value) for every non-zero entry
	template <typename F> void forEach(F f) const
	{
		for( int i = 0; i < TOP_SIDE * TOP_SIDE; i++ )
		{
			Mid *mid = top[i];
			if( mid == nullptr ) continue;
			for( int j = 0; j < MID_SIDE * MID_SIDE; j++ )
			{
				Leaf *leaf = mid->leaves[j];
				if( leaf == nullptr ) continue;
				for( int k = 0; k < LEAF_SIDE * LEAF_SIDE; k++ )
				{
					if( leaf->entries[k] != T() ) f( leaf->entries[k] );
				}
			}
		}
	}
};

typedef SparseChunkGrid<LevelChunk *> LevelChunkGrid;

// The pages of the sun's shadow map: which squares of it exist, how sharp each is and where it lies in the pool
module ShadowPages;

import Common;

// How many pages lie across the square that each level covers around the eye, and how many that square has
public static const int ShadowPagesAcross = 64;
public static const uint ShadowPagesPerLevel = 4096;

// How many texels a page has across, how many of them on each side belong to its neighbors, and the rest
public static const float ShadowPageTexels = 128.0;
public static const float ShadowPageBorder = 4.0;
public static const float ShadowPageInside = 120.0;

// How many pages lie side by side in the pool
public static const uint ShadowPoolAcross = 64;

// Casters are drawn into tiles of so many pages across, which are copied into the pool: a triangle that covers many
// pages is then drawn once
public static const int ShadowBlockPages = 4;

// How many blocks of that many pages the square of a level touches across, and how many it touches
public static const uint ShadowBlocksAcross = 17;
public static const uint ShadowBlocksPerLevel = 289;

// How many texels a tile has across, and how many tiles lie side by side
public static const float ShadowTileTexels = 488.0;
public static const uint ShadowTilesAcross = 8;

// Bits of a table entry: it has a page, the page was drawn this frame, and it holds what is no longer true
public static const uint ShadowEntryValid = 1u << 31;
public static const uint ShadowEntryDrawn = 1u << 20;
public static const uint ShadowEntryStale = 1u << 21;

// Another bit: a caster in it moved, by less than half a texel
public static const uint ShadowEntryLater = 1u << 22;

// And one more: something in it sways, and its turn comes in one of the next frames
public static const uint ShadowEntrySways = 1u << 23;

// Bits of a block until it has its tile: it draws a page of what sways, one that waited in the frame before, and one that is
// new or in which a caster moved
public static const uint ShadowBlockSways = 1u << 29;
public static const uint ShadowBlockWaited = 1u << 30;
public static const uint ShadowBlockMoved = 1u << 31;

// Shadows of what only sways are drawn every so many frames. Each of four blocks side by side has another turn, so all frames
// take about as long
public static const uint ShadowSwayTurns = 4;

// How many tiles of a frame go to what only sways. What gets none comes first in the next frame
public static const uint ShadowSwayTiles = 48;

// A page is thrown away after this many frames without being seen when a caster in it changes. One frame looks at one
// pixel of sixteen, so only pages with a few pixels go too early, and those show the next level
public static const uint ShadowPageKeptAge = 4;

// The share of a level over which it blends into the next one
public static const float ShadowLevelBlend = 0.2;

// One level of pages: its texels are twice as wide as those of the level before it
public struct FShadowLevel
{
    // Where the eye lies inside its page, from 0 to 1, now and last frame
    public float2 EyePlace;
    public float2 LastEyePlace;

    // The page the eye is in, now and last frame, counted from the world's origin
    public int2 EyePage;
    public int2 LastEyePage;

    // Centimeters across one texel, and across the inside of one page
    public float TexelSize;
    public float PageSize;
};

// One page of the pool
public struct FShadowPage
{
    // 1 plus its place in the table; 0 for a free page
    public uint Owner;

    // How many frames ago the camera last saw it
    public uint Age;

    // How many pages it lies away from the one the eye is in
    public int2 FromEye;

    // While it is drawn again: its entry of the table before, which still holds when no tile is left for it; 0 for a new page
    public uint Before;
};

// What the update of the pages counts in one frame
public struct FShadowPageCounts
{
    // The pages to draw again, the places that ask for a page, and those that got one
    public uint Redrawn;
    public uint Asked;
    public uint Given;

    // The pages in use that the camera sees
    public uint Wanted;

    // By age: how many pages can be given away, and where the next of them goes in the list
    public uint Ages[8];
    public uint AgePlaces[8];

    // By level: how many ask, where they start in the list, and how many of its pages are drawn
    public uint LevelAsks[16];
    public uint LevelPlaces[16];
    public uint LevelDrawn[16];

    // The levels that draw a page, and how many they are
    public uint DrawnLevels[16];
    public uint DrawnLevelCount;

    // By level: how many blocks cannot wait for their tile, and how many of those had their turn
    public uint LevelBlocks[16];
    public uint LevelTiles[16];
};

// What the pages keep from frame to frame
public struct FShadowPageState
{
    // By how many levels all shadows are coarser because the pool is too small, for this frame and the next
    public float Bias;
    public float NextBias;

    // The most pages drawn in one frame, 0 for the whole pool, and how many the last frame drew
    public uint Budget;
    public uint Drawn;

    // How many tiles the last frame asked for, and how many of them could not wait
    public uint Tiles;
    public uint UrgentTiles;

    // For how many frames in a row there were too few for those
    public uint ShortFrames;
};

// How many casters' instances the pages of a frame need, and whether some did not fit
public struct FShadowInstanceCount
{
    public uint Used;
    public uint Dropped;
};

// One caster in one block of pages: the block's number, and in the high half its tile
public struct FShadowInstance
{
    public uint Section;
    public uint Block;
};

// All that one view knows of its shadow map
public struct FShadowPages
{
    // The axes of the map in the world, the last one the way the light travels
    public float3 Right;
    public uint LevelCount;
    public float3 Down;
    public uint PageCount;
    public float3 Along;

    // The map's texture, a pool of pages
    public uint Map;

    // One texel as a share of the pool
    public float2 PoolTexel;

    // The share of its depth that a centimeter takes
    public float DepthPerCentimeter;

    // Depth is told from the middle of a cell: which one the eye is in, how long one is, and where the eye is in it
    public int DepthCell;
    public float DepthCellSize;
    public float EyeDepth;

    // How wide a shadow's texels may be: at any distance, and on top for each centimeter of it
    public float DetailBase;
    public float DetailPerDistance;

    // The texture that holds the tiles, how many there are, and one of its texels as a share of it
    public uint Tiles;
    public uint TileCount;
    public float2 TilesTexel;

    // By place, level by level: the page there, and 1 when the camera sees it; and by page who has it
    public uint* Table;
    public uint* Marks;
    public FShadowPage* Pages;

    // By row of each level's square: a bit for each page drawn this frame
    public uint2* Rows;

    // The same for the pages in which a caster changed, for those in which one sways, and for those in which one moved too
    // little to show yet
    public uint2* ChangedRows;
    public uint2* SwayingRows;
    public uint2* WaitingRows;

    // By block of each level's square: 1 plus its tile, 0 when it draws no page
    public uint* Blocks;

    // The places that ask for a page, the pages that can be given away, and the pages drawn this frame
    public uint* Asking;
    public uint* Offered;
    public uint* Drawn;
    public FShadowPageCounts* Counts;
    public FShadowPageState* State;
    public FShadowInstanceCount* InstanceCount;
    public FShadowLevel Levels[16];
};

// Where Position, relative to the eye, lies on level Level, in pages from the corner of the one the eye is in
public float2 GetShadowPlace(FShadowPages* Pages, uint Level, float3 Position)
{
    return Pages.Levels[Level].EyePlace
           + float2(dot(Pages.Right, Position), dot(Pages.Down, Position)) / Pages.Levels[Level].PageSize;
}

// The place in the table of Page of level Level, counted from the world's origin
public uint GetShadowEntry(uint Level, int2 Page)
{
    const uint2 Slot = uint2(Page & (ShadowPagesAcross - 1));
    return Level * ShadowPagesPerLevel + Slot.y * uint(ShadowPagesAcross) + Slot.x;
}

// How many pages the place Entry of the table lies away from EyePage, the page the eye is in
public int2 GetFromEye(uint Entry, int2 EyePage)
{
    const int2 Slot = int2(int(Entry) & (ShadowPagesAcross - 1), (int(Entry) / ShadowPagesAcross) & (ShadowPagesAcross - 1));
    const int Half = ShadowPagesAcross / 2;
    return ((Slot - EyePage + Half) & (ShadowPagesAcross - 1)) - Half;
}

// True when a level's square around the eye holds the page FromEye away
public bool IsInSquare(int2 FromEye)
{
    const int Half = ShadowPagesAcross / 2;
    return all(FromEye >= -Half) && all(FromEye < Half);
}

// How deep a point Along centimeters down the light from the eye is, told from a cell CellsAway before the eye's
public float GetShadowDepth(FShadowPages* Pages, float Along, int CellsAway)
{
    const float FromMiddle = Pages.EyeDepth + Along + float(CellsAway) * Pages.DepthCellSize;
    return 0.5 - FromMiddle * Pages.DepthPerCentimeter;
}

// How many cells the eye is past the one that the page of Entry tells its depth from
public int GetCellsAway(FShadowPages* Pages, uint Entry)
{
    const int Away = (Pages.DepthCell - int((Entry >> 12) & 0xFFu)) & 0xFF;
    return Away < 128 ? Away : Away - 256;
}

// The table entry of page Page of the pool, drawn this frame
public uint MakeShadowEntry(FShadowPages* Pages, uint Page)
{
    return ShadowEntryValid | ShadowEntryDrawn | (uint(Pages.DepthCell & 0xFF) << 12) | Page;
}

// The level whose texels are as wide as a pixel at Position, relative to the eye, with a fraction
public float GetShadowLevel(FShadowPages* Pages, float3 Position, float Bias)
{
    const float Texel = Pages.DetailBase + Pages.DetailPerDistance * length(Position);
    return clamp(log2(Texel / Pages.Levels[0].TexelSize) + Bias, 0.0, float(Pages.LevelCount - 1));
}

// A page found for a point
public struct FShadowPlace
{
    // Its table entry, 0 when no level has one, and its level
    public uint Entry;
    public uint Level;

    // Where the point lies inside the page, from 0 to 1
    public float2 Inside;
};

// The sharpest page from level Level on that holds Position, relative to the eye
public FShadowPlace FindShadowPage(FShadowPages* Pages, uint Level, float3 Position)
{
    FShadowPlace Found;
    Found.Entry = 0;
    Found.Inside = float2(0.0);
    for (Found.Level = Level; Found.Level < Pages.LevelCount; ++Found.Level)
    {
        const float2 Place = GetShadowPlace(Pages, Found.Level, Position);
        const int2 FromEye = int2(floor(Place));
        if (!IsInSquare(FromEye))
        {
            continue;
        }
        const uint Entry = Pages.Table[GetShadowEntry(Found.Level, Pages.Levels[Found.Level].EyePage + FromEye)];
        if ((Entry & ShadowEntryValid) != 0)
        {
            Found.Entry = Entry;
            Found.Inside = Place - float2(FromEye);
            return Found;
        }
    }
    return Found;
}

// The texel of the pool where page Page starts
public float2 GetPageCorner(uint Page)
{
    return float2(Page % ShadowPoolAcross, Page / ShadowPoolAcross) * ShadowPageTexels;
}

// The pages of one level that a caster may lie in, as rows and columns of the level's square; Low past High for none
public struct FShadowRect
{
    public uint Level;
    public int2 Low;
    public int2 High;
};

// The pages of level Level that Sphere, relative to the eye, may lie in, their borders included
public FShadowRect GetShadowRect(FShadowPages* Pages, uint Level, float4 Sphere)
{
    const float2 Place = GetShadowPlace(Pages, Level, Sphere.xyz) + float(ShadowPagesAcross / 2);
    const float Radius = Sphere.w / Pages.Levels[Level].PageSize + (ShadowPageBorder + 0.5) / ShadowPageInside;
    const float Most = float(ShadowPagesAcross);
    FShadowRect Rect;
    Rect.Level = Level;
    Rect.Low = int2(clamp(floor(Place - Radius), 0.0, Most));
    Rect.High = int2(clamp(floor(Place + Radius), -1.0, Most - 1.0));
    return Rect;
}

// How many pages before the corner of level Level's square its first block starts
public int2 GetBlockShift(FShadowPages* Pages, uint Level)
{
    return (Pages.Levels[Level].EyePage - ShadowPagesAcross / 2) & (ShadowBlockPages - 1);
}

// The number of the block of level Level that holds the page InSquare away from the corner of the level's square
public uint GetShadowBlock(FShadowPages* Pages, uint Level, int2 InSquare)
{
    const uint2 Block = uint2(InSquare + GetBlockShift(Pages, Level)) / uint(ShadowBlockPages);
    return Level * ShadowBlocksPerLevel + Block.y * ShadowBlocksAcross + Block.x;
}

// The texel where tile Tile starts
public float2 GetTileCorner(uint Tile)
{
    return float2(Tile % ShadowTilesAcross, Tile / ShadowTilesAcross) * ShadowTileTexels;
}

// The columns of Rect, a bit for each
public uint2 GetColumns(FShadowRect Rect)
{
    // All bits from Low to High, in two halves
    const uint2 From = uint2(Rect.Low.x < 32 ? 0xFFFFFFFFu << Rect.Low.x : 0u,
                             Rect.Low.x < 32 ? 0xFFFFFFFFu : 0xFFFFFFFFu << (Rect.Low.x - 32));
    const uint2 To = uint2(Rect.High.x < 32 ? 0xFFFFFFFFu >> (31 - Rect.High.x) : 0xFFFFFFFFu,
                           Rect.High.x < 32 ? 0u : 0xFFFFFFFFu >> (63 - Rect.High.x));
    return From & To;
}

// True when Rect holds a page drawn this frame
public bool TouchesDrawnPage(FShadowPages* Pages, FShadowRect Rect)
{
    if (Rect.Low.x > Rect.High.x)
    {
        return false;
    }
    const uint2 Columns = GetColumns(Rect);
    for (int Row = Rect.Low.y; Row <= Rect.High.y; ++Row)
    {
        if (any((Pages.Rows[Rect.Level * uint(ShadowPagesAcross) + uint(Row)] & Columns) != 0u))
        {
            return true;
        }
    }
    return false;
}

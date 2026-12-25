// Keeps the pages of the sun's shadow map: throws away what changed, and gives a page to each place the camera
// sees that has none. Each entry point runs after the one before it

import Common;
import Culling;
import ShadowPages;

// How many threads to start and what to draw this frame, as the GPU reads it
struct FShadowArgs
{
    // The groups that give pages, and those that cull the casters: one row for each level that draws
    uint3 GiveGroups;
    uint Unused;
    uint3 CullGroups;

    // The draw that copies the pages out of their tiles
    uint CopyCorners;
    uint CopyPages;
    uint CopyFirstCorner;
    uint CopyFirstPage;
};

struct FShadowUpdateConstants
{
    FShadowPages* Pages;
    FShadowArgs* Args;

    // The spheres of the casters that changed, where they were and where they are, in the world, and how many
    float4* Changed;
    uint ChangedCount;

    // How many section records culling looks at
    uint SectionCount;

    // The eye, relative to the world's origin
    float3 Eye;

    // 1 when the light turned, so that last frame's marks only tell about where the pages are now
    uint Turned;

    // Where culling counts; null for no count
    FCullCounts* Totals;

    // From which of the changed casters on only the wind moves them, and for them a bit for each level that follows this
    // frame: where a texel is wide, a shadow that lags by less than half of one looks the same
    uint FirstSwaying;
    uint SwayingLevels;
};

[[vk::push_constant]]
ConstantBuffer<FShadowUpdateConstants> Constants;

// Past this many cells the eye is too far down or up the light for the depth that a page holds
static const int MostCellsAway = 2;

// The kind of a page that stays, and how many kinds are given away: free ones first, then by age
static const uint StaysKind = 7;
static const uint GivenKinds = 7;

// True when last frame's casters or tiles did not all fit
bool IsUnfinished()
{
    return Constants.Pages.InstanceCount->Dropped != 0 || Constants.Pages.State->Tiles > Constants.Pages.TileCount;
}

// Shadows get coarser by steps of so many levels, when more than this share of the pool is needed, or when tiles were
// short for so many frames
static const float BiasStep = 0.25;
static const float MostFilled = 0.9;
static const uint MostShortFrames = 8;

// How many pages may be drawn this frame. After a frame whose casters did not all fit it is half as many
uint GetBudget()
{
    FShadowPages* Pages = Constants.Pages;
    if (IsUnfinished())
    {
        return max(Pages.State->Drawn / 2, 1u);
    }
    const uint Budget = Pages.State->Budget;
    return Budget == 0 ? Pages.PageCount : min(Budget * 2, Pages.PageCount);
}

// True for the pages around the eye on the coarsest level, which always exist, so every point has a shadow
bool AlwaysExists(uint Level, int2 FromEye)
{
    return Level + 1 == Constants.Pages.LevelCount && all(FromEye >= -2) && all(FromEye < 2);
}

// How soon Page of the pool is given away; StaysKind for never
uint GetKind(FShadowPage Page)
{
    if (Page.Owner == 0)
    {
        return 0;
    }
    if (Page.Age == 0 || (Constants.Pages.Table[Page.Owner - 1] & ShadowEntryDrawn) != 0)
    {
        return StaysKind;
    }
    return 6 - min(firstbithigh(Page.Age), 5u);
}

// Lists page Index of the pool as the Place-th one drawn this frame
void AddDrawn(uint Place, uint Index, uint Level, int2 FromEye)
{
    FShadowPages* Pages = Constants.Pages;
    Pages.Drawn[Place] = Index;
    const int2 InSquare = FromEye + ShadowPagesAcross / 2;
    const uint Row = Level * uint(ShadowPagesAcross) + uint(InSquare.y);
    InterlockedOr(Pages.Blocks[GetShadowBlock(Pages, Level, InSquare)], 1u);
    if (InSquare.x < 32)
    {
        InterlockedOr(Pages.Rows[Row].x, 1u << InSquare.x);
    }
    else
    {
        InterlockedOr(Pages.Rows[Row].y, 1u << (InSquare.x - 32));
    }
}

// Marks the pages of level Thread.y that hold the changed caster Thread.x
[shader("compute")]
[numthreads(64, 1, 1)]
void ChangeMain(uint3 Thread : SV_DispatchThreadID)
{
    FShadowPages* Pages = Constants.Pages;
    if (Thread.x >= Constants.ChangedCount)
    {
        return;
    }
    const float4 Changed = Constants.Changed[Thread.x];
    const uint Level = Thread.y;
    if (Thread.x >= Constants.FirstSwaying && (Constants.SwayingLevels & (1u << Level)) == 0)
    {
        return;
    }
    if (Changed.w < 0.5 * Pages.Levels[Level].TexelSize)
    {
        return;
    }
    const FShadowRect Rect = GetShadowRect(Pages, Level, float4(Changed.xyz - Constants.Eye, Changed.w));
    if (Rect.Low.x > Rect.High.x)
    {
        return;
    }
    const uint2 Columns = GetColumns(Rect);
    for (int Row = Rect.Low.y; Row <= Rect.High.y; ++Row)
    {
        // Read first: casters that move together find most of their pages marked
        const uint Place = Level * uint(ShadowPagesAcross) + uint(Row);
        const uint2 New = Columns & ~Pages.ChangedRows[Place];
        if (New.x != 0)
        {
            InterlockedOr(Pages.ChangedRows[Place].x, New.x);
        }
        if (New.y != 0)
        {
            InterlockedOr(Pages.ChangedRows[Place].y, New.y);
        }
    }
}

// True when a caster changed in the page FromEye away on level Level
bool HasChanged(uint Level, int2 FromEye)
{
    const int2 InSquare = FromEye + ShadowPagesAcross / 2;
    const uint2 Columns = Constants.Pages.ChangedRows[Level * uint(ShadowPagesAcross) + uint(InSquare.y)];
    return (Columns[InSquare.x / 32] & (1u << (InSquare.x % 32))) != 0;
}

// Goes through the pool: frees the pages that left their level's square, and draws those again that changed
[shader("compute")]
[numthreads(64, 1, 1)]
void KeepMain(uint3 Thread : SV_DispatchThreadID)
{
    FShadowPages* Pages = Constants.Pages;
    const uint Index = Thread.x;
    if (Index >= Pages.PageCount)
    {
        return;
    }
    FShadowPage Page = Pages.Pages[Index];
    if (Page.Owner != 0)
    {
        const uint Place = Page.Owner - 1;
        const uint Level = Place / ShadowPagesPerLevel;
        const FShadowLevel Held = Pages.Levels[Level];
        const int2 FromEye = GetFromEye(Place, Held.LastEyePage) + Held.LastEyePage - Held.EyePage;
        uint Entry = Pages.Table[Place];
        const bool bSeen = Pages.Marks[Place] != 0 || AlwaysExists(Level, FromEye);
        const bool bUnfinished = IsUnfinished() && (Entry & ShadowEntryDrawn) != 0;
        const bool bChanged = (IsInSquare(FromEye) && HasChanged(Level, FromEye)) || (Entry & ShadowEntryStale) != 0 || bUnfinished
                              || abs(GetCellsAway(Pages, Entry)) > MostCellsAway;
        Page.Age = bSeen ? 0 : min(Page.Age + 1, 255u);
        Page.FromEye = FromEye;
        if (!IsInSquare(FromEye) || (bChanged && Page.Age >= ShadowPageKeptAge))
        {
            Pages.Table[Place] = 0;
            Page.Owner = 0;
        }
        else
        {
            Entry &= ~(ShadowEntryDrawn | ShadowEntryStale);
            if (bChanged)
            {
                uint Order;
                InterlockedAdd(Pages.Counts->Redrawn, 1u, Order);
                if (Order < GetBudget())
                {
                    Entry = MakeShadowEntry(Pages, Index);
                    AddDrawn(Order, Index, Level, FromEye);
                    InterlockedAdd(Pages.Counts->LevelDrawn[Level], 1u);
                }
                else
                {
                    Entry |= ShadowEntryStale;
                }
            }
            Pages.Table[Place] = Entry;
            if (bSeen)
            {
                InterlockedAdd(Pages.Counts->Wanted, 1u);
            }
        }
        Pages.Pages[Index] = Page;
    }
    InterlockedAdd(Pages.Counts->Ages[GetKind(Page)], 1u);
}

// True when the camera saw the page FromEye away on level Level last frame
bool WasSeen(uint Level, int2 FromEye)
{
    FShadowPages* Pages = Constants.Pages;
    const FShadowLevel Held = Pages.Levels[Level];
    if (Constants.Turned == 0)
    {
        const int2 Before = FromEye + Held.EyePage - Held.LastEyePage;
        return IsInSquare(Before)
               && Pages.Marks[GetShadowEntry(Level, Held.LastEyePage + Before)] != 0;
    }

    // Under another light the pages lie elsewhere, but as far from the eye as before: up to four old ones hold it
    const int2 First = FromEye + int2(floor(Held.LastEyePlace - Held.EyePlace));
    for (int Corner = 0; Corner < 4; ++Corner)
    {
        const int2 Before = First + int2(Corner % 2, Corner / 2);
        if (IsInSquare(Before)
            && Pages.Marks[GetShadowEntry(Level, Held.LastEyePage + Before)] != 0)
        {
            return true;
        }
    }
    return false;
}

// Goes through the table: lists the places that need a page and have none
[shader("compute")]
[numthreads(64, 1, 1)]
void AskMain(uint3 Thread : SV_DispatchThreadID)
{
    FShadowPages* Pages = Constants.Pages;
    const uint Entry = Thread.x;
    const uint Level = Entry / ShadowPagesPerLevel;
    const int2 FromEye = GetFromEye(Entry, Pages.Levels[Level].EyePage);
    if ((Pages.Table[Entry] & ShadowEntryValid) != 0 || !(AlwaysExists(Level, FromEye) || WasSeen(Level, FromEye)))
    {
        return;
    }
    const uint Count = WaveActiveCountBits(true);
    const uint Before = WavePrefixCountBits(true);
    uint First = 0;
    if (WaveIsFirstLane())
    {
        InterlockedAdd(Pages.Counts->Asked, Count, First);
        InterlockedAdd(Pages.Counts->LevelAsks[Level], Count);
    }
    Pages.Asking[WaveReadLaneFirst(First) + Before] = Entry;
}

// Decides who gets a page: the coarser levels first, from the free pages and then from those unseen the longest
[shader("compute")]
[numthreads(1, 1, 1)]
void PlanMain()
{
    FShadowPages* Pages = Constants.Pages;
    FShadowPageCounts* Counts = Pages.Counts;
    const uint Budget = GetBudget();
    const uint Redrawn = min(Counts->Redrawn, Budget);
    uint Free = 0;
    for (uint Kind = 0; Kind < GivenKinds; ++Kind)
    {
        Counts->AgePlaces[Kind] = Free;
        Free += Counts->Ages[Kind];
    }
    const uint Given = min(Counts->Asked, min(Free, Budget - Redrawn));
    Counts->Given = Given;
    uint Start = 0;
    uint DrawnLevels = 0;
    for (uint Coarser = 0; Coarser < Pages.LevelCount; ++Coarser)
    {
        const uint Level = Pages.LevelCount - 1 - Coarser;
        const uint Asks = Counts->LevelAsks[Level];
        Counts->LevelPlaces[Level] = Start;
        if (Counts->LevelDrawn[Level] > 0 || (Asks > 0 && Start < Given))
        {
            Counts->DrawnLevels[DrawnLevels++] = Level;
        }
        Start += Asks;
    }
    Constants.Args->GiveGroups = uint3(Given > 0 ? (Counts->Asked + 63) / 64 : 0, 1, 1);
    Constants.Args->CullGroups = uint3(DrawnLevels > 0 ? (Constants.SectionCount + 63) / 64 : 0, DrawnLevels, 1);
    Constants.Args->CopyCorners = 6;
    Constants.Args->CopyPages = Redrawn + Given;
    Constants.Args->CopyFirstCorner = 0;
    Constants.Args->CopyFirstPage = 0;

    // A pool that is nearly full makes all shadows coarser, as far as it takes: half a level needs half the pages. Too
    // few tiles only do so when they stay too few, as a rush of a few frames says nothing of the next ones
    FShadowPageState* State = Pages.State;
    const uint Wanted = Counts->Wanted + Counts->Asked;
    State->Bias = State->NextBias;
    State->ShortFrames = State->Tiles > Pages.TileCount ? State->ShortFrames + 1 : 0;
    const float Filled = float(Wanted) / (float(Pages.PageCount) * MostFilled);
    if (Filled > 1.0)
    {
        State->NextBias = min(State->Bias + ceil(log2(Filled) * 2.0) * BiasStep, 6.0);
    }
    else if (State->ShortFrames >= MostShortFrames)
    {
        State->NextBias = min(State->Bias + BiasStep, 6.0);
        State->ShortFrames = 0;
    }
    else if (State->Bias > 0.0 && Filled < 0.68 && State->Tiles * 3 < Pages.TileCount * 2)
    {
        // Again as sharp as fits: a step needs at most 1.41 times the pages and the tiles
        State->NextBias = max(State->Bias - BiasStep, 0.0);
    }
    State->Tiles = 0;
    State->Budget = Budget;
    State->Drawn = Redrawn + Given;
    if (Constants.Totals != nullptr)
    {
        Constants.Totals->ShadowTiles = 0;
        Constants.Totals->ShadowPagesDrawn = Redrawn + Given;
        Constants.Totals->ShadowPagesSeen = Wanted;
        Constants.Totals->ShadowPagesMissing = Counts->Asked - Given;
    }
}

// Goes through the pool again: lists the pages that are given away
[shader("compute")]
[numthreads(64, 1, 1)]
void OfferMain(uint3 Thread : SV_DispatchThreadID)
{
    FShadowPages* Pages = Constants.Pages;
    if (Thread.x >= Pages.PageCount || Pages.Counts->Given == 0)
    {
        return;
    }
    const uint Kind = GetKind(Pages.Pages[Thread.x]);
    if (Kind == StaysKind)
    {
        return;
    }
    uint Place;
    InterlockedAdd(Pages.Counts->AgePlaces[Kind], 1u, Place);
    Pages.Offered[Place] = Thread.x;
}

// Gives each place that asks its page, as far as there are enough
[shader("compute")]
[numthreads(64, 1, 1)]
void GiveMain(uint3 Thread : SV_DispatchThreadID)
{
    FShadowPages* Pages = Constants.Pages;
    FShadowPageCounts* Counts = Pages.Counts;
    if (Thread.x >= Counts->Asked)
    {
        return;
    }
    const uint Entry = Pages.Asking[Thread.x];
    const uint Level = Entry / ShadowPagesPerLevel;
    uint Order;
    InterlockedAdd(Counts->LevelPlaces[Level], 1u, Order);
    if (Order >= Counts->Given)
    {
        return;
    }
    const uint Index = Pages.Offered[Order];
    const uint Before = Pages.Pages[Index].Owner;
    if (Before != 0)
    {
        Pages.Table[Before - 1] = 0;
    }
    FShadowPage Page;
    Page.Owner = Entry + 1;
    Page.Age = 0;
    Page.FromEye = GetFromEye(Entry, Pages.Levels[Level].EyePage);
    Pages.Pages[Index] = Page;
    Pages.Table[Entry] = MakeShadowEntry(Pages, Index);
    AddDrawn(Pages.State->Drawn - Counts->Given + Order, Index, Level, Page.FromEye);
}

// Gives each block that draws a page its tile
[shader("compute")]
[numthreads(64, 1, 1)]
void TileMain(uint3 Thread : SV_DispatchThreadID)
{
    FShadowPages* Pages = Constants.Pages;
    if (Thread.x >= Pages.LevelCount * ShadowBlocksPerLevel || Pages.Blocks[Thread.x] == 0)
    {
        return;
    }
    uint Tile;
    InterlockedAdd(Pages.State->Tiles, 1u, Tile);
    if (Constants.Totals != nullptr)
    {
        InterlockedAdd(Constants.Totals->ShadowTiles, 1u);
    }

    // A block without a tile is drawn next frame
    Pages.Blocks[Thread.x] = Tile < Pages.TileCount ? Tile + 1 : 0;
}

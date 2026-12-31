#include "Tiles/Libraries/LTileLayersLibrary.h"

#include "Core/Containers/Types/TDenseMap.h"
#include "Tiles/Components/CTileLayerComponent.h"
#include "Tiles/Libraries/LTileTextLibrary.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Types/FScenePlane.h"

/** The tiles of a chunk, and the cells of it that a search found */
struct FSearchedChunk final
{
    /** The tiles */
    TArray<FTile> Cells;

    /** One bit for each cell, by row */
    TArray<uint32> Found;
};

int32 LTileLayersLibrary::FindPlace(const CTileLayerComponent& Layer, FTileCell Chunk)
{
    int32 First = 0;
    int32 End = Layer.Chunks.Num();
    while (First < End)
    {
        const int32 Middle = (First + End) / 2;
        const FTileChunk& Each = Layer.Chunks[Middle];
        if (Each.Y != Chunk.Y ? Each.Y < Chunk.Y : Each.X < Chunk.X)
        {
            First = Middle + 1;
        }
        else
        {
            End = Middle;
        }
    }
    return First;
}

FTile LTileLayersLibrary::GetTile(const CTileLayerComponent& Layer, FTileCell Cell)
{
    const FTileCell Chunk = FTileChunk::GetChunk(Cell);
    const int32 Place = FindPlace(Layer, Chunk);
    const bool bThere = Layer.Chunks.IsValidIndex(Place) && FTileCell(Layer.Chunks[Place].X, Layer.Chunks[Place].Y) == Chunk;
    return bThere ? LTileTextLibrary::ReadOne(Layer.Chunks[Place].Tiles, FTileChunk::GetPlace(Cell)) : FTile();
}

template <typename ChangeType>
bool LTileLayersLibrary::ChangeChunk(CTileLayerComponent& Layer, FTileCell Chunk, const ChangeType& Change)
{
    const int32 Place = FindPlace(Layer, Chunk);
    const bool bThere = Layer.Chunks.IsValidIndex(Place) && FTileCell(Layer.Chunks[Place].X, Layer.Chunks[Place].Y) == Chunk;
    FTile Cells[FTileChunk::Count];
    if (bThere)
    {
        LTileTextLibrary::Read(Layer.Chunks[Place].Tiles, Cells);
    }
    Change(TArrayView<FTile>(Cells));
    FString Text = LTileTextLibrary::Write(Cells);
    if (bThere ? Layer.Chunks[Place].Tiles == Text : Text.IsEmpty())
    {
        return false;
    }

    // A chunk without any tile is not kept
    if (Text.IsEmpty())
    {
        Layer.Chunks.RemoveAt(Place);
        return true;
    }
    if (!bThere)
    {
        FTileChunk Made;
        Made.X = Chunk.X;
        Made.Y = Chunk.Y;
        Layer.Chunks.Insert(MoveTemp(Made), Place);
    }
    Layer.Chunks[Place].Tiles = MoveTemp(Text);
    return true;
}

bool LTileLayersLibrary::SetTile(CTileLayerComponent& Layer, FTileCell Cell, FTile Tile)
{
    return ChangeChunk(Layer, FTileChunk::GetChunk(Cell), [Cell, Tile](TArrayView<FTile> Cells)
    {
        Cells[FTileChunk::GetPlace(Cell)] = Tile;
    });
}

bool LTileLayersLibrary::SetTiles(CTileLayerComponent& Layer, TArrayView<const FTileChange> Changes)
{
    // Those of one chunk together, each chunk read and written once
    TArray<FTileChange> Sorted;
    Sorted.Append(Changes.GetData(), Changes.Num());
    Sorted.StableSort([](const FTileChange& Left, const FTileChange& Right)
    {
        const FTileCell A = FTileChunk::GetChunk(Left.Cell);
        const FTileCell B = FTileChunk::GetChunk(Right.Cell);
        return A.Y != B.Y ? A.Y < B.Y : A.X < B.X;
    });
    bool bChanged = false;
    for (int32 First = 0; First < Sorted.Num();)
    {
        const FTileCell Chunk = FTileChunk::GetChunk(Sorted[First].Cell);
        int32 End = First;
        while (End < Sorted.Num() && FTileChunk::GetChunk(Sorted[End].Cell) == Chunk)
        {
            ++End;
        }
        bChanged |= ChangeChunk(Layer, Chunk, [&Sorted, First, End](TArrayView<FTile> Cells)
        {
            for (int32 Index = First; Index < End; ++Index)
            {
                Cells[FTileChunk::GetPlace(Sorted[Index].Cell)] = Sorted[Index].Tile;
            }
        });
        First = End;
    }
    return bChanged;
}

bool LTileLayersLibrary::FillBox(CTileLayerComponent& Layer, FTileCell Min, FTileCell Max, FTile Tile)
{
    bool bChanged = false;
    const FTileCell First = FTileChunk::GetChunk(Min);
    const FTileCell Last = FTileChunk::GetChunk(Max);
    for (int32 Y = First.Y; Y <= Last.Y; ++Y)
    {
        for (int32 X = First.X; X <= Last.X; ++X)
        {
            const FTileCell Start = FTileCell(X * FTileChunk::Across, Y * FTileChunk::Across);
            const int32 Left = LMathLibrary::Max(Min.X - Start.X, 0);
            const int32 Right = LMathLibrary::Min(Max.X - Start.X, FTileChunk::Across - 1);
            const int32 Bottom = LMathLibrary::Max(Min.Y - Start.Y, 0);
            const int32 Top = LMathLibrary::Min(Max.Y - Start.Y, FTileChunk::Across - 1);
            bChanged |= ChangeChunk(Layer, FTileCell(X, Y), [=](TArrayView<FTile> Cells)
            {
                for (int32 Row = Bottom; Row <= Top; ++Row)
                {
                    for (int32 Column = Left; Column <= Right; ++Column)
                    {
                        Cells[Row * FTileChunk::Across + Column] = Tile;
                    }
                }
            });
        }
    }
    return bChanged;
}

TArray<FTileCell> LTileLayersLibrary::FindArea(const CTileLayerComponent& Layer, FTileCell Start, FTileCell Min, FTileCell Max, int32 MostCells)
{
    TArray<FTileCell> Area;
    const FTile Wanted = GetTile(Layer, Start);
    TDenseMap<uint64, int32> Places;
    TArray<TUniquePtr<FSearchedChunk>> Chunks;
    const auto Take = [&](FTileCell Cell)
    {
        if (Wanted.IsEmpty() && (Cell.X < Min.X || Cell.Y < Min.Y || Cell.X > Max.X || Cell.Y > Max.Y))
        {
            return;
        }
        const FTileCell Chunk = FTileChunk::GetChunk(Cell);
        const uint64 Key = static_cast<uint64>(static_cast<uint32>(Chunk.Y)) << 32 | static_cast<uint32>(Chunk.X);
        const int32* Place = Places.Find(Key);
        if (Place == nullptr)
        {
            FSearchedChunk& Made = *Chunks.Emplace(MakeUnique<FSearchedChunk>());
            Made.Cells.SetNum(FTileChunk::Count);
            Made.Found.SetNum(FTileChunk::Across, 0);
            const int32 Index = FindPlace(Layer, Chunk);
            if (Layer.Chunks.IsValidIndex(Index) && FTileCell(Layer.Chunks[Index].X, Layer.Chunks[Index].Y) == Chunk)
            {
                LTileTextLibrary::Read(Layer.Chunks[Index].Tiles, Made.Cells);
            }
            Place = &Places.Add(Key, Chunks.Num() - 1);
        }
        FSearchedChunk& Searched = *Chunks[*Place];
        uint32& Row = Searched.Found[Cell.Y & (FTileChunk::Across - 1)];
        const uint32 Bit = 1u << (Cell.X & (FTileChunk::Across - 1));
        if ((Row & Bit) == 0 && Area.Num() < MostCells && Searched.Cells[FTileChunk::GetPlace(Cell)] == Wanted)
        {
            Row |= Bit;
            Area.Add(Cell);
        }
    };

    // What was found is also the list of those whose neighbors are still to look at
    Take(Start);
    for (int32 Next = 0; Next < Area.Num(); ++Next)
    {
        const FTileCell Cell = Area[Next];
        Take(FTileCell(Cell.X - 1, Cell.Y));
        Take(FTileCell(Cell.X + 1, Cell.Y));
        Take(FTileCell(Cell.X, Cell.Y - 1));
        Take(FTileCell(Cell.X, Cell.Y + 1));
    }
    return Area;
}

FTileCell LTileLayersLibrary::FindCell(FEntity Entity, const FVector& Location)
{
    const FScenePlane Plane = FScenePlane::Of(*Entity.GetWorld());
    const FTransform& Place = Entity.GetComponent<CTransformComponent>().World;
    const FVector2 Size = Entity.GetComponent<CTileLayerComponent>().GetCellSize();
    const FVector2 Offset = (Plane.ToPlane(Location) - Plane.ToPlane(Place.Location)).Rotated(-Plane.ToPlaneAngle(Place.Rotation));
    return FTileCell(static_cast<int32>(LMathLibrary::Floor(Offset.X / Size.X)), static_cast<int32>(LMathLibrary::Floor(Offset.Y / Size.Y)));
}

FVector LTileLayersLibrary::GetMiddle(FEntity Entity, FTileCell Cell)
{
    const FScenePlane Plane = FScenePlane::Of(*Entity.GetWorld());
    const FTransform& Place = Entity.GetComponent<CTransformComponent>().World;
    const FVector2 Size = Entity.GetComponent<CTileLayerComponent>().GetCellSize();
    const FVector2 Offset = FVector2((static_cast<float>(Cell.X) + 0.5f) * Size.X, (static_cast<float>(Cell.Y) + 0.5f) * Size.Y);
    return Plane.FromPlane(Plane.ToPlane(Place.Location) + Offset.Rotated(Plane.ToPlaneAngle(Place.Rotation)), Plane.GetDepth(Place.Location));
}

bool LTileLayersLibrary::FindBounds(const CTileLayerComponent& Layer, FTileCell& OutMin, FTileCell& OutMax)
{
    if (Layer.Chunks.IsEmpty())
    {
        return false;
    }
    FTileCell Low = FTileCell(Layer.Chunks[0].X, Layer.Chunks[0].Y);
    FTileCell High = Low;
    for (const FTileChunk& Chunk : Layer.Chunks)
    {
        Low = FTileCell(LMathLibrary::Min(Low.X, Chunk.X), LMathLibrary::Min(Low.Y, Chunk.Y));
        High = FTileCell(LMathLibrary::Max(High.X, Chunk.X), LMathLibrary::Max(High.Y, Chunk.Y));
    }
    OutMin = FTileCell(Low.X * FTileChunk::Across, Low.Y * FTileChunk::Across);
    OutMax = FTileCell(High.X * FTileChunk::Across + FTileChunk::Across - 1, High.Y * FTileChunk::Across + FTileChunk::Across - 1);
    return true;
}

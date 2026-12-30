#include "Tiles/Subsystems/STileLayersSubsystem.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Physics2D/Components/COutlines2DComponent.h"
#include "Physics2D/Subsystems/SPhysics2DSubsystem.h"
#include "Rendering/Types/RenderingTypes.h"
#include "Tiles/Libraries/LTileLayersLibrary.h"
#include "Tiles/Libraries/LTileOutlinesLibrary.h"
#include "Tiles/Libraries/LTileTextLibrary.h"
#include "Tiles/Types/FTileSet.h"
#include "Tiles/Types/FTileShapes.h"
#include "World/DataFiles/Subsystems/SDataLibrarySubsystem.h"
#include "World/Objects/MSession.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Types/FScenePlane.h"

static_assert(FTileChunk::Across == FRenderTileChunk::Across, "The renderer takes the chunks as they are");

/** The last cell of a chunk */
static constexpr FTileCell LastCell = FTileCell(FTileChunk::Across - 1, FTileChunk::Across - 1);

/** The box around the cells of a chunk that Before and After have different tiles in; Before is null when there was none */
static void FindChange(const TArray<uint32>* Before, const TArray<uint32>& After, FTileCell& OutMin, FTileCell& OutMax)
{
    OutMin = Before != nullptr ? LastCell : FTileCell();
    OutMax = Before != nullptr ? FTileCell() : LastCell;
    for (int32 Place = 0; Before != nullptr && Place < FTileChunk::Count; ++Place)
    {
        if ((*Before)[Place] != After[Place])
        {
            const FTileCell Cell = FTileCell(Place % FTileChunk::Across, Place / FTileChunk::Across);
            OutMin = FTileCell(LMathLibrary::Min(OutMin.X, Cell.X), LMathLibrary::Min(OutMin.Y, Cell.Y));
            OutMax = FTileCell(LMathLibrary::Max(OutMax.X, Cell.X), LMathLibrary::Max(OutMax.Y, Cell.Y));
        }
    }
}

STileLayersSubsystem::STileLayersSubsystem() = default;

STileLayersSubsystem::~STileLayersSubsystem() = default;

void STileLayersSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    // After gameplay changed tiles, and before the physics takes what is solid
    FSubsystemType Type;
    Type.Group = ETickGroup::PrePhysics;
    Type.bLast = true;
    Type.bInEditor = true;
    Type.UsedWith = {&LReflectionLibrary::GetStruct<CTileLayerComponent>()};
    Types.RegisterSubsystem<STileLayersSubsystem>(MoveTemp(Type));
}

void STileLayersSubsystem::Initialize(MSession& Session)
{
    Files = Session.FindSubsystem<SDataLibrarySubsystem>();
    Assets = Session.FindSubsystem<MAssetRegistry>();
    Jobs = Session.FindSubsystem<MJobSystem>();
}

void STileLayersSubsystem::OnFixedUpdate(MWorld& World, float)
{
    Follow(World);
}

void STileLayersSubsystem::OnUpdate(MWorld& World, float)
{
    Follow(World);
}

void STileLayersSubsystem::OnEditUpdate(MWorld& World, float)
{
    Follow(World);
}

bool STileLayersSubsystem::FindBounds(FEntity Entity, FVector& OutMin, FVector& OutMax) const
{
    FTileCell Min;
    FTileCell Max;
    const CTileLayerComponent* const Layer = Entity.FindComponent<CTileLayerComponent>();
    if (Layer == nullptr || !LTileLayersLibrary::FindBounds(*Layer, Min, Max))
    {
        return false;
    }
    OutMin = LTileLayersLibrary::GetMiddle(Entity, Min);
    OutMax = OutMin;
    for (const FTileCell Cell : {Max, FTileCell(Min.X, Max.Y), FTileCell(Max.X, Min.Y)})
    {
        const FVector Middle = LTileLayersLibrary::GetMiddle(Entity, Cell);
        OutMin = FVector::Min(OutMin, Middle);
        OutMax = FVector::Max(OutMax, Middle);
    }
    return true;
}

void STileLayersSubsystem::Follow(MWorld& World)
{
    ENGINE_TRACE_SCOPE("Tiles.Follow");
    TakenCount = 0;

    // A set whose file changed is read again
    if (Assets != nullptr && SeenChanges != Assets->GetChangeCount())
    {
        const TArray<FAssetId> Changed = Assets->GetChangedAssets(SeenChanges);
        SeenChanges = Assets->GetChangeCount();
        for (const TUniquePtr<FLayer>& Layer : Layers.GetRecords())
        {
            if (Layer->SetId.IsSet() && Changed.Contains(*Layer->SetId))
            {
                const CTileLayerComponent& Component = Layer->Entity.GetComponent<CTileLayerComponent>();
                TakeSet(*Layer, Component.TileSet);
                MakeOutlines(*Layer, Component);
            }
        }
    }
    Layers.Follow(World,
        [](FLayer& Layer)
        {
            if (Layer.Entity.IsValid() && Layer.Entity.HasComponent<COutlines2DComponent>())
            {
                Layer.Entity.RemoveComponent<COutlines2DComponent>();
            }
        },
        [this](FLayer& Layer)
        {
            const CTileLayerComponent& Component = Layer.Entity.GetComponent<CTileLayerComponent>();
            if (!Layer.SetId.IsSet() || *Layer.SetId != Component.TileSet)
            {
                TakeSet(Layer, Component.TileSet);
            }
            TakeChunks(Layer, Component);
            MakeOutlines(Layer, Component);
        });
    ENGINE_TRACE_COUNTER("Tiles.Taken", TakenCount);
}

void STileLayersSubsystem::TakeSet(FLayer& Layer, FAssetId Id)
{
    const FTileSet* const Set = Files != nullptr && Id.IsValid() ? Files->Find<FTileSet>(Id) : nullptr;
    Layer.SetId = Id;
    Layer.Shapes = Set != nullptr ? MakeUnique<FTileShapes>(*Set) : MakeUnique<FTileShapes>();
    Layer.Drawn.Texture = Set != nullptr ? Set->Texture : FAssetId();
    if (Set != nullptr)
    {
        Layer.Drawn.PictureSize = Set->TileSize;
        Layer.Drawn.Spacing = Set->Spacing;
        Layer.Drawn.Offset = Set->Offset;
    }
    for (FChunk& Chunk : Layer.Chunks)
    {
        Chunk.bChanged = true;
    }
}

void STileLayersSubsystem::MarkAround(FLayer& Layer, int32 X, int32 Y, FTileCell Min, FTileCell Max)
{
    static constexpr int32 Reach = LTileOutlinesLibrary::Reach;
    for (int32 Row = Min.Y < Reach ? Y - 1 : Y; Row <= (Max.Y > LastCell.Y - Reach ? Y + 1 : Y); ++Row)
    {
        for (int32 Column = Min.X < Reach ? X - 1 : X; Column <= (Max.X > LastCell.X - Reach ? X + 1 : X); ++Column)
        {
            if (const int32* const Place = Layer.Places.Find(GetKey(Column, Row)))
            {
                Layer.Chunks[*Place].bChanged = true;
            }
        }
    }
}

void STileLayersSubsystem::TakeChunks(FLayer& Layer, const CTileLayerComponent& Component)
{
    // Those that are gone give their places to new ones
    TArray<int32> Changed;
    TArray<uint8> Stays;
    Stays.SetNum(Layer.Chunks.Num(), 0);
    int32 Known = 0;
    for (const FTileChunk& Chunk : Component.Chunks)
    {
        const int32* const Place = Layer.Places.Find(GetKey(Chunk.X, Chunk.Y));
        if (Place != nullptr && Stays[*Place] == 0)
        {
            Stays[*Place] = 1;
            ++Known;
        }
    }
    bool bSame = Known == Layer.Places.Num();
    for (int32 Place = 0; !bSame && Place < Stays.Num(); ++Place)
    {
        FChunk& Chunk = Layer.Chunks[Place];
        if (Stays[Place] == 0 && Chunk.Cells.IsValid())
        {
            MarkAround(Layer, Chunk.From.X, Chunk.From.Y, FTileCell(), LastCell);
            Layer.Places.Remove(GetKey(Chunk.From.X, Chunk.From.Y));
            Chunk.From = FTileChunk();
            Chunk.Cells = nullptr;
            Chunk.bChanged = true;
            Layer.Free.Add(Place);
        }
    }

    // Those that are new or have other tiles
    for (const FTileChunk& Chunk : Component.Chunks)
    {
        const int32* const Found = Layer.Places.Find(GetKey(Chunk.X, Chunk.Y));
        int32 Place = Found != nullptr ? *Found : IndexNone;
        if (Place != IndexNone && Layer.Chunks[Place].From.Tiles == Chunk.Tiles)
        {
            continue;
        }
        if (Place == IndexNone)
        {
            Place = !Layer.Free.IsEmpty() ? Layer.Free.Pop() : Layer.Chunks.Num();
            Layer.Chunks.SetNum(LMathLibrary::Max(Layer.Chunks.Num(), Place + 1));
            Layer.Places.Add(GetKey(Chunk.X, Chunk.Y), Place);
        }
        Layer.Chunks[Place].From = Chunk;
        Changed.Add(Place);
    }
    bSame = bSame && Changed.IsEmpty();
    TakenCount += Changed.Num();
    TArray<FTileCell> Min;
    TArray<FTileCell> Max;
    Min.SetNum(Changed.Num());
    Max.SetNum(Changed.Num());
    MJobSystem::RunEach(Jobs, Changed.Num(), 8, [&Layer, &Changed, &Min, &Max](int32 Index)
    {
        FChunk& Chunk = Layer.Chunks[Changed[Index]];
        const TSharedPtr<TArray<uint32>> Cells = MakeShared<TArray<uint32>>();
        Cells->SetNum(FTileChunk::Count);
        LTileTextLibrary::Read(Chunk.From.Tiles, TArrayView<FTile>(reinterpret_cast<FTile*>(Cells->GetData()), Cells->Num()));
        FindChange(Chunk.Cells.Get(), *Cells, Min[Index], Max[Index]);
        Chunk.Cells = Cells;
    });
    for (int32 Index = 0; Index < Changed.Num(); ++Index)
    {
        const FTileChunk& Chunk = Layer.Chunks[Changed[Index]].From;
        MarkAround(Layer, Chunk.X, Chunk.Y, Min[Index], Max[Index]);
    }
    if (bSame && Layer.Drawn.Chunks.IsValid())
    {
        return;
    }
    const TSharedPtr<TArray<FRenderTileChunk>> Drawn = MakeShared<TArray<FRenderTileChunk>>();
    for (const FChunk& Chunk : Layer.Chunks)
    {
        if (Chunk.Cells.IsValid())
        {
            FRenderTileChunk& Each = Drawn->Emplace();
            Each.X = Chunk.From.X;
            Each.Y = Chunk.From.Y;
            Each.Cells = Chunk.Cells;
        }
    }
    Layer.Drawn.Chunks = Drawn;
}

void STileLayersSubsystem::MakeOutlines(FLayer& Layer, const CTileLayerComponent& Component)
{
    const FVector2 CellSize = Component.GetCellSize();
    if (Layer.bCollides != Component.bCollides || Layer.CellSize != CellSize)
    {
        Layer.bCollides = Component.bCollides;
        Layer.CellSize = CellSize;
        for (FChunk& Chunk : Layer.Chunks)
        {
            Chunk.bChanged = true;
        }
    }
    const FEntity Entity = Layer.Entity;
    const COutlines2DComponent* const Before = Entity.FindComponent<COutlines2DComponent>();
    if (!Component.bCollides)
    {
        if (Before != nullptr)
        {
            Entity.RemoveComponent<COutlines2DComponent>();
        }
        return;
    }

    // What came out the same stays the piece that it was, so the physics leaves it alone
    TArray<int32> Changed;
    for (int32 Place = 0; Place < Layer.Chunks.Num(); ++Place)
    {
        if (Layer.Chunks[Place].bChanged)
        {
            Layer.Chunks[Place].bChanged = false;
            Changed.Add(Place);
        }
    }
    TArray<TSharedPtr<const FOutline2D>> Made;
    Made.SetNum(Changed.Num());
    MJobSystem::RunEach(Jobs, Changed.Num(), 4, [&Layer, &Changed, &Made, Before, CellSize](int32 Index)
    {
        const FChunk& Chunk = Layer.Chunks[Changed[Index]];
        if (!Chunk.Cells.IsValid())
        {
            return;
        }
        FTilesAround Around;
        for (int32 Beside = 0; Beside < 9; ++Beside)
        {
            const int32* const Place = Layer.Places.Find(GetKey(Chunk.From.X + Beside % 3 - 1, Chunk.From.Y + Beside / 3 - 1));
            Around.Chunks[Beside] = Place != nullptr ? reinterpret_cast<const FTile*>(Layer.Chunks[*Place].Cells->GetData()) : nullptr;
        }
        Made[Index] = LTileOutlinesLibrary::Make(Around, *Layer.Shapes, FTileCell(Chunk.From.X, Chunk.From.Y), CellSize);
        const TSharedPtr<const FOutline2D> Old = Before != nullptr && Before->Pieces.IsValidIndex(Changed[Index]) ? Before->Pieces[Changed[Index]] : nullptr;
        if (Old.IsValid() && Made[Index].IsValid() && *Old == *Made[Index])
        {
            Made[Index] = Old;
        }
    });
    bool bSame = Before != nullptr && Before->Friction == Component.Friction && Before->Restitution == Component.Restitution && Before->Pieces.Num() == Layer.Chunks.Num();
    for (int32 Index = 0; bSame && Index < Changed.Num(); ++Index)
    {
        bSame = Before->Pieces[Changed[Index]] == Made[Index];
    }
    if (bSame)
    {
        return;
    }
    Entity.GetWorld()->NeedSubsystem<SPhysics2DSubsystem>();
    COutlines2DComponent& Outlines = Entity.FindOrAddComponent<COutlines2DComponent>();
    Outlines.Friction = Component.Friction;
    Outlines.Restitution = Component.Restitution;
    Outlines.Pieces.SetNum(Layer.Chunks.Num());
    for (int32 Index = 0; Index < Changed.Num(); ++Index)
    {
        Outlines.Pieces[Changed[Index]] = Made[Index];
    }
}

void STileLayersSubsystem::AddToView(MWorld& World, FSceneView& View) const
{
    const FScenePlane Plane = FScenePlane::Of(World);
    const float Blend = World.GetDrawnBlend();
    for (const TUniquePtr<FLayer>& Layer : Layers.GetRecords())
    {
        const CTileLayerComponent* const Component = Layer->Entity.IsValid() ? Layer->Entity.FindComponent<CTileLayerComponent>() : nullptr;
        if (Component == nullptr || !Component->bVisible || !Layer->Drawn.Texture.IsValid() || !Layer->Drawn.Chunks.IsValid() || Layer->Drawn.Chunks->IsEmpty())
        {
            continue;
        }
        const CTransformComponent& Transform = Layer->Entity.GetComponent<CTransformComponent>();
        const FTransform Place = Transform.bMoved ? FTransform::Blend(Transform.PreviousWorld, Transform.World, Blend) : Transform.World;
        const float Angle = Plane.ToPlaneAngle(Place.Rotation);
        const FVector2 CellSize = Component->GetCellSize();
        FRenderTiles& Tiles = View.Tiles.Emplace(Layer->Drawn);
        Tiles.Entity = Layer->Entity;
        Tiles.Origin = Place.Location;
        Tiles.Right = Plane.FromPlane(FVector2(CellSize.X, 0.0f).Rotated(Angle));
        Tiles.Up = Plane.FromPlane(FVector2(0.0f, CellSize.Y).Rotated(Angle));
        Tiles.Tint = Component->Tint;
        Tiles.bLit = Component->bLit;
        Tiles.DrawOrder = Component->DrawOrder;
    }
}

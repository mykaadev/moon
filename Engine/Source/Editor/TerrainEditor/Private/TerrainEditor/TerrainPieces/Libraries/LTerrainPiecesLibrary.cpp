#include "TerrainEditor/TerrainPieces/Libraries/LTerrainPiecesLibrary.h"

#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "Terrain/Components/CTerrainComponent.h"
#include "Terrain/Components/CTerrainModifierComponent.h"
#include "Terrain/Components/CTerrainVolumeComponent.h"
#include "Terrain/Libraries/LTerrainBrushesLibrary.h"
#include "Terrain/Libraries/LTerrainSurfaceLibrary.h"
#include "Terrain/Subsystems/STerrainSubsystem.h"
#include "Terrain/Types/ETerrainVolumeUse.h"
#include "TerrainEditor/TerrainPieces/Registries/MTerrainPieceRegistry.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Types/DebugTypes.h"
#include "World/Objects/MWorld.h"
#include "World/Splines/Components/CSplineComponent.h"
#include "World/Splines/Types/FSplinePoint.h"

/** The names that say a surface suits a road, or a cliff */
static constexpr FStringView RoadNames[] = {"Road", "Asphalt", "Gravel", "Path", "Dirt"};
static constexpr FStringView RockNames[] = {"Rock", "Cliff", "Stone"};

/** How far the lines around a modifier lie above the ground, in centimeters, and the most steps of one of them */
static constexpr float OutlineLift = 10.0f;
static constexpr int32 MostSteps = 200;

TResult<FEntity> LTerrainPiecesLibrary::Place(IEditorContext& Editor, const FTerrainPieceDesc& Desc, const FTerrainSpot& Spot)
{
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(FString::Format("Add {}", Desc.Name), EChangeSource::Editor);
    FCommandArguments Arguments;
    Arguments.SetArgument("name", Desc.Name);
    Arguments.SetArgument("parent", LWorldCommandsLibrary::GetReference(Spot.Terrain));
    const TOptional<FCommandResult> Made = Editor.RunCommand("entity.create", Arguments);
    const FEntity Entity = Made.IsSet() ? LWorldCommandsLibrary::GetResultEntity(Editor.GetShownWorld(), *Made) : FEntity();
    if (!Entity.IsValid())
    {
        (void)Transactions.Cancel();
        return MakeError("No entity can be made for the {}.", Desc.Name);
    }
    FTransform Local(Spot.Point, FQuat::Identity(), FVector::One());
    const FVector Down(Spot.Normal.X, Spot.Normal.Y, 0.0f);
    if (Desc.bFacesDownhill && Down.Length() > 1.0e-3f)
    {
        Local.Rotation = FQuat::FromAxisAngle(FVector::Up(), LMathLibrary::Atan2(Down.Y, Down.X));
    }
    Entity.EditComponent<CTransformComponent>().Local = Local;
    if (Desc.Width > 0.0f)
    {
        CSplineComponent Spline;
        Spline.bClosed = Desc.bClosed;
        Spline.Points.Add(FSplinePoint(FVector::Zero(), Desc.Width));
        Entity.AddComponent(Spline);
    }
    if (Desc.Fill)
    {
        Desc.Fill(Entity, Spot);
    }
    if (int32* const Order = FindOrderToEdit(Entity))
    {
        // After all the others of its sort
        TArray<FEntity> Others;
        Entity.HasComponent<CTerrainVolumeComponent>() ? GatherVolumes(Spot.Terrain, Others) : GatherModifiers(Spot.Terrain, Others);
        for (const FEntity Other : Others)
        {
            *Order = Other != Entity ? LMathLibrary::Max(*Order, *FindOrder(Other) + 1) : *Order;
        }
    }
    Editor.GetShownWorld().RefreshTransforms();
    Transactions.End();
    Editor.Select(Entity);
    if (Desc.Width > 0.0f)
    {
        FCommandArguments Drawing;
        Drawing.SetArgument("on", "true");
        (void)Editor.RunCommand("spline.draw", Drawing);
    }
    return Entity;
}

int32 LTerrainPiecesLibrary::FindSurface(FEntity Terrain, TArrayView<const FStringView> Names)
{
    const TArray<FMaterialLayer>& Layers = Terrain.GetComponent<CTerrainComponent>().Layers;
    for (const FStringView Name : Names)
    {
        for (int32 Index = 0; Index < Layers.Num(); ++Index)
        {
            if (Layers[Index].Name.ToLower().Contains(FString(Name).ToLower()))
            {
                return Index + 1;
            }
        }
    }
    return 0;
}

TSharedPtr<const FTerrainGround> LTerrainPiecesLibrary::FindGround(FEntity Terrain)
{
    const STerrainSubsystem* const Terrains = Terrain.IsValid() ? Terrain.GetWorld()->FindSubsystem<STerrainSubsystem>() : nullptr;
    return Terrains != nullptr ? Terrains->FindGround(Terrain) : TSharedPtr<const FTerrainGround>();
}

FEntity LTerrainPiecesLibrary::FindTerrain(FEntity Entity)
{
    for (FEntity Each = Entity; Each.IsValid(); Each = Each.GetParent())
    {
        if (Each.HasComponent<CTerrainComponent>())
        {
            return Each;
        }
    }
    return FEntity();
}

TOptional<FTerrainSpot> LTerrainPiecesLibrary::FindSpot(FEntity Terrain, FVector2 Point)
{
    const TSharedPtr<const FTerrainGround> Ground = FindGround(Terrain);
    if (!Ground.IsValid())
    {
        return {};
    }
    FTerrainSpot Spot;
    Spot.Terrain = Terrain;
    Spot.Point = FVector(Point.X, Point.Y, LTerrainSurfaceLibrary::SampleHeight(*Ground, Point));
    const FVector2 Cell = LTerrainSurfaceLibrary::GetCellSize(*Ground);
    Spot.Normal = LTerrainBrushesLibrary::GetNormal(*Ground, Spot.Point, LMathLibrary::Max(Cell.X, Cell.Y) * 2.0f);
    return Spot;
}

/** Adds the entities under Terrain that have a ComponentType to Out, by its Order */
template <typename ComponentType>
static void GatherBelow(FEntity Terrain, TArray<FEntity>& Out)
{
    TArray<FEntity> Above;
    Above.Add(Terrain);
    while (!Above.IsEmpty())
    {
        const FEntity Entity = Above.Last();
        Above.RemoveAt(Above.Num() - 1);
        if (Entity != Terrain && Entity.HasComponent<ComponentType>())
        {
            Out.Add(Entity);
        }

        // The last child goes first onto the list, so that the first one is taken next
        const TArray<FEntity> Children = Entity.GetChildren();
        for (int32 Index = Children.Num() - 1; Index >= 0; --Index)
        {
            if (!Children[Index].HasComponent<CGeneratedComponent>() && !Children[Index].HasComponent<CTerrainComponent>())
            {
                Above.Add(Children[Index]);
            }
        }
    }
    Out.StableSort([](FEntity A, FEntity B)
    {
        return A.GetComponent<ComponentType>().Order < B.GetComponent<ComponentType>().Order;
    });
}

void LTerrainPiecesLibrary::GatherModifiers(FEntity Terrain, TArray<FEntity>& Out)
{
    GatherBelow<CTerrainModifierComponent>(Terrain, Out);
}

void LTerrainPiecesLibrary::GatherVolumes(FEntity Terrain, TArray<FEntity>& Out)
{
    GatherBelow<CTerrainVolumeComponent>(Terrain, Out);
}

const int32* LTerrainPiecesLibrary::FindOrder(FEntity Entity)
{
    if (const CTerrainModifierComponent* const Modifier = Entity.FindComponent<CTerrainModifierComponent>())
    {
        return &Modifier->Order;
    }
    const CTerrainVolumeComponent* const Volume = Entity.FindComponent<CTerrainVolumeComponent>();
    return Volume != nullptr ? &Volume->Order : nullptr;
}

int32* LTerrainPiecesLibrary::FindOrderToEdit(FEntity Entity)
{
    if (CTerrainModifierComponent* const Modifier = Entity.FindComponentToEdit<CTerrainModifierComponent>())
    {
        return &Modifier->Order;
    }
    CTerrainVolumeComponent* const Volume = Entity.FindComponentToEdit<CTerrainVolumeComponent>();
    return Volume != nullptr ? &Volume->Order : nullptr;
}

void LTerrainPiecesLibrary::AddOutlines(FEntity Entity, FColor Color, TArray<FDebugShape>& Out)
{
    const FEntity Terrain = Entity.IsValid() ? FindTerrain(Entity.GetParent()) : FEntity();
    const TSharedPtr<const FTerrainGround> Ground = FindGround(Terrain);
    if (!Ground.IsValid() || FindOrder(Entity) == nullptr)
    {
        return;
    }
    const FTransform Space = Terrain.ComputeWorldTransform();
    FTerrainAreaSource Source;
    Source.Space = Entity.ComputeWorldTransform().GetRelativeTo(Space);
    if (const CSplineComponent* const Spline = Entity.FindComponent<CSplineComponent>())
    {
        Source.Spline = MSplinePath(*Spline, Source.Space);
    }
    TArray<TArray<FVector>> Lines;
    const CTerrainModifierComponent* const Modifier = Entity.FindComponent<CTerrainModifierComponent>();
    const CTerrainVolumeComponent* const Volume = Entity.FindComponent<CTerrainVolumeComponent>();
    if (Volume != nullptr && Volume->Shape.Get() != nullptr)
    {
        Lines = Volume->Shape.Get()->GetOutlines(Source);
    }
    else if (Modifier != nullptr && Modifier->Area.Get() != nullptr)
    {
        // Flat lines go over the ground
        const FVector2 Cell = LTerrainSurfaceLibrary::GetCellSize(*Ground);
        for (const TArray<FVector2>& Flat : Modifier->Area.Get()->GetOutlines(Source))
        {
            TArray<FVector>& Line = Lines.Emplace();
            for (int32 Index = 0; Index < Flat.Num(); ++Index)
            {
                const FVector2 From = Flat[LMathLibrary::Max(Index - 1, 0)];
                const FVector2 Way = Flat[Index] - From;
                const int32 Steps = LMathLibrary::Clamp(static_cast<int32>(Way.Length() / (Cell.X * 2.0f)), 1, MostSteps);
                for (int32 Step = 1; Step <= Steps; ++Step)
                {
                    const FVector2 Point = From + Way * (static_cast<float>(Step) / static_cast<float>(Steps));
                    Line.Add(FVector(Point.X, Point.Y, LTerrainSurfaceLibrary::SampleHeight(*Ground, Point) + OutlineLift));
                }
            }
        }
    }
    for (const TArray<FVector>& Line : Lines)
    {
        for (int32 Index = 1; Index < Line.Num(); ++Index)
        {
            FDebugShape& Shape = Out.Emplace();
            Shape.From = Space.TransformPosition(Line[Index - 1]);
            Shape.To = Space.TransformPosition(Line[Index]);
            Shape.Thickness = 1.5f;
            Shape.bOnTop = true;
            Shape.Color = Color;
        }
    }
}

/** A modifier of a circle Radius wide that fades over Falloff, with Height as its first action */
static CTerrainModifierComponent MakeRound(float Radius, float Falloff, float Height)
{
    FTerrainCircleArea Area;
    Area.Radius = Radius;
    FTerrainRaiseAction Raise;
    Raise.Height = Height;
    CTerrainModifierComponent Modifier;
    Modifier.Area = Area;
    Modifier.Falloff = Falloff;
    Modifier.Actions.Add(Raise);
    return Modifier;
}

void LTerrainPiecesLibrary::RegisterPieces(MTerrainPieceRegistry& Pieces)
{
    FString Group = "Shape";
    const auto Add = [&Pieces, &Group](FStringView Name, FUIIcon Icon, FStringView Description,
                         TFunction<void(FEntity, const FTerrainSpot&)> Fill, float Width = 0.0f)
    {
        FTerrainPieceDesc Desc;
        Desc.Id = FName::FromRuntime(Name);
        Desc.Group = Group;
        Desc.Name = FString(Name);
        Desc.Icon = Icon;
        Desc.Description = FString(Description);
        Desc.Width = Width;
        Desc.Fill = MoveTemp(Fill);
        Pieces.Register(MoveTemp(Desc));
    };
    Add("Hill", "TerrainEditor.Hill",
        "A round hill. Its Radius, Falloff and Height are in its details",
        [](FEntity Entity, const FTerrainSpot&)
        {
            Entity.AddComponent(MakeRound(300.0f, 2500.0f, 800.0f));
        });
    Add("Mountain", "TerrainEditor.Mountain",
        "A mountain with ridges, its steep ground painted with rock where the terrain has such a surface",
        [](FEntity Entity, const FTerrainSpot& Spot)
        {
            CTerrainModifierComponent Modifier = MakeRound(600.0f, 7000.0f, 4500.0f);
            FTerrainNoiseAction Ridges;
            Ridges.Height = 900.0f;
            Ridges.Noise.Scale = 4000.0f;
            Ridges.Noise.Octaves = 6;
            Ridges.Noise.Fractal = ENoiseFractal::Ridged;
            Modifier.Actions.Add(Ridges);
            if (const int32 Rock = FindSurface(Spot.Terrain, RockNames); Rock > 0)
            {
                FTerrainPaintAction Paint;
                Paint.Surface = Rock;
                Paint.Slope = FVector2(30.0f, 90.0f);
                Paint.Seam = 0.0f;
                Modifier.Actions.Add(Paint);
            }
            Entity.AddComponent(Modifier);
        });
    Add("Hollow", "TerrainEditor.Hollow",
        "A round hollow in the ground",
        [](FEntity Entity, const FTerrainSpot&)
        {
            Entity.AddComponent(MakeRound(500.0f, 1500.0f, -500.0f));
        });
    Add("Flat Ground", "TerrainEditor.FlatGround",
        "A flat place, such as for a house, as high as where you click",
        [](FEntity Entity, const FTerrainSpot&)
        {
            CTerrainModifierComponent Modifier;
            Modifier.Area = FTerrainBoxArea();
            Modifier.Actions.Add(FTerrainFlattenAction());
            Modifier.Falloff = 600.0f;
            Entity.AddComponent(Modifier);
        });
    Add("Hills Everywhere", "TerrainEditor.HillsEverywhere",
        "Rolling hills over the whole terrain",
        [](FEntity Entity, const FTerrainSpot&)
        {
            FTerrainNoiseAction Hills;
            Hills.Height = 500.0f;
            Hills.Noise.Scale = 7000.0f;
            Hills.Noise.Octaves = 5;
            CTerrainModifierComponent Modifier;
            Modifier.Area = FTerrainWholeArea();
            Modifier.Actions.Add(Hills);
            Entity.AddComponent(Modifier);
        });
    Add("Road", "TerrainEditor.Road",
        "A road that you draw point by point. It evens out the ground under it",
        [](FEntity Entity, const FTerrainSpot& Spot)
        {
            CTerrainModifierComponent Modifier;
            Modifier.Area = FTerrainSplineArea();
            Modifier.Actions.Add(FTerrainFlattenAction());
            Modifier.Falloff = 500.0f;
            if (const int32 Surface = FindSurface(Spot.Terrain, RoadNames); Surface > 0)
            {
                FTerrainPaintAction Paint;
                Paint.Surface = Surface;
                Paint.Ragged = 40.0f;
                Modifier.Actions.Add(Paint);
            }
            Entity.AddComponent(Modifier);
        },
        500.0f);
    Group = "Caves and Arches";
    const auto Make = [](const auto& Shape, FEntity Terrain)
    {
        CTerrainVolumeComponent Volume;
        Volume.Shape = Shape;
        Volume.Surface = FindSurface(Terrain, RockNames);
        return Volume;
    };
    Add("Tunnel", "TerrainEditor.Tunnel",
        "A tunnel that you draw point by point: click one side of a hill, then the other. The points are its floor",
        [Make](FEntity Entity, const FTerrainSpot& Spot)
        {
            Entity.AddComponent(Make(FTerrainTunnelShape(), Spot.Terrain));
        },
        400.0f);
    Add("Cave", "TerrainEditor.Cave",
        "A cave around where you click. Click a slope, so that it opens there",
        [Make](FEntity Entity, const FTerrainSpot& Spot)
        {
            Entity.AddComponent(Make(FTerrainCaveShape(), Spot.Terrain));
        });
    Add("Arch", "TerrainEditor.Arch",
        "A bow of rock that stands where you click",
        [Make](FEntity Entity, const FTerrainSpot& Spot)
        {
            CTerrainVolumeComponent Volume = Make(FTerrainArchShape(), Spot.Terrain);
            Volume.Use = ETerrainVolumeUse::Add;
            Volume.Blend = 200.0f;
            Entity.AddComponent(Volume);
        });
    Add("Cellar", "TerrainEditor.Cellar",
        "A room with straight walls that you click into the ground",
        [Make](FEntity Entity, const FTerrainSpot& Spot)
        {
            CTerrainVolumeComponent Volume = Make(FTerrainBoxShape(), Spot.Terrain);
            Volume.Blend = 0.0f;
            Volume.Roughness = 0.0f;
            Entity.AddComponent(Volume);
        });
}

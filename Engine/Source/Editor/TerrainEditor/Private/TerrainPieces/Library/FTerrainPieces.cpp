#include "TerrainPieces/Library/FTerrainPieces.h"

#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "Components/Data/Components.h"
#include "Debug/DebugTypes.h"
#include "EditorContext/MEditorContext.h"
#include "Splines/Components/SplineComponents.h"
#include "Terrain/Components/TerrainComponents.h"
#include "Terrain/Components/TerrainModifierComponents.h"
#include "Terrain/Components/TerrainVolumeComponents.h"
#include "Terrain/Library/FTerrainBrushes.h"
#include "Terrain/Library/FTerrainSurface.h"
#include "Terrain/MTerrain.h"
#include "TerrainPieces/MTerrainPieces.h"
#include "Transactions/MTransactions.h"
#include "World/MWorld.h"

/** The names that say a surface suits a road, or a cliff */
static constexpr FStringView RoadNames[] = {"Road", "Asphalt", "Gravel", "Path", "Dirt"};
static constexpr FStringView RockNames[] = {"Rock", "Cliff", "Stone"};

/** How far the lines around a modifier lie above the ground, in centimeters, and the most steps of one of them */
static constexpr float OutlineLift = 10.0f;
static constexpr int32 MostSteps = 200;

TResult<MEntity> FTerrainPieces::Place(MEditorContext& Editor, const FTerrainPieceDesc& Desc, const FTerrainSpot& Spot)
{
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(FString::Format("Add {}", Desc.Name), EChangeSource::Editor);
    MCommandArguments Arguments;
    Arguments.SetArgument("name", Desc.Name);
    Arguments.SetArgument("parent", FWorldCommands::GetReference(Spot.Terrain));
    const TOptional<FCommandResult> Made = Editor.RunCommand("entity.create", Arguments);
    const MEntity Entity = Made.IsSet() ? FWorldCommands::GetResultEntity(Editor.GetShownWorld(), *Made) : MEntity();
    if (!Entity.IsValid())
    {
        (void)Transactions.Cancel();
        return MakeError("No entity can be made for the {}.", Desc.Name);
    }
    FTransform Local(Spot.Point, FQuat::Identity(), FVector::One());
    const FVector Down(Spot.Normal.X, Spot.Normal.Y, 0.0f);
    if (Desc.bFacesDownhill && Down.Length() > 1.0e-3f)
    {
        Local.Rotation = FQuat::FromAxisAngle(FVector::Up(), FMath::Atan2(Down.Y, Down.X));
    }
    Entity.EditComponent<FTransformComponent>().Local = Local;
    if (Desc.Width > 0.0f)
    {
        FSplineComponent Spline;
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
        TArray<MEntity> Others;
        Entity.HasComponent<FTerrainVolumeComponent>() ? GatherVolumes(Spot.Terrain, Others) : GatherModifiers(Spot.Terrain, Others);
        for (const MEntity Other : Others)
        {
            *Order = Other != Entity ? FMath::Max(*Order, *FindOrder(Other) + 1) : *Order;
        }
    }
    Editor.GetShownWorld().RefreshTransforms();
    Transactions.End();
    Editor.Select(Entity);
    if (Desc.Width > 0.0f)
    {
        MCommandArguments Drawing;
        Drawing.SetArgument("on", "true");
        (void)Editor.RunCommand("spline.draw", Drawing);
    }
    return Entity;
}

int32 FTerrainPieces::FindSurface(MEntity Terrain, TArrayView<const FStringView> Names)
{
    const TArray<FMaterialLayer>& Layers = Terrain.GetComponent<FTerrainComponent>().Layers;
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

TSharedPtr<const FTerrainGround> FTerrainPieces::FindGround(MEntity Terrain)
{
    const MTerrain* const Terrains = Terrain.IsValid() ? Terrain.GetWorld()->FindSubsystem<MTerrain>() : nullptr;
    return Terrains != nullptr ? Terrains->FindGround(Terrain) : TSharedPtr<const FTerrainGround>();
}

MEntity FTerrainPieces::FindTerrain(MEntity Entity)
{
    for (MEntity Each = Entity; Each.IsValid(); Each = Each.GetParent())
    {
        if (Each.HasComponent<FTerrainComponent>())
        {
            return Each;
        }
    }
    return MEntity();
}

TOptional<FTerrainSpot> FTerrainPieces::FindSpot(MEntity Terrain, FVector2 Point)
{
    const TSharedPtr<const FTerrainGround> Ground = FindGround(Terrain);
    if (!Ground.IsValid())
    {
        return {};
    }
    FTerrainSpot Spot;
    Spot.Terrain = Terrain;
    Spot.Point = FVector(Point.X, Point.Y, FTerrainSurface::SampleHeight(*Ground, Point));
    const FVector2 Cell = FTerrainSurface::GetCellSize(*Ground);
    Spot.Normal = FTerrainBrushes::GetNormal(*Ground, Spot.Point, FMath::Max(Cell.X, Cell.Y) * 2.0f);
    return Spot;
}

/** Adds the entities under Terrain that have a ComponentType to Out, by its Order */
template <typename ComponentType>
static void GatherBelow(MEntity Terrain, TArray<MEntity>& Out)
{
    TArray<MEntity> Above;
    Above.Add(Terrain);
    while (!Above.IsEmpty())
    {
        const MEntity Entity = Above.Last();
        Above.RemoveAt(Above.Num() - 1);
        if (Entity != Terrain && Entity.HasComponent<ComponentType>())
        {
            Out.Add(Entity);
        }

        // The last child goes first onto the list, so that the first one is taken next
        const TArray<MEntity> Children = Entity.GetChildren();
        for (int32 Index = Children.Num() - 1; Index >= 0; --Index)
        {
            if (!Children[Index].HasComponent<FGeneratedComponent>() && !Children[Index].HasComponent<FTerrainComponent>())
            {
                Above.Add(Children[Index]);
            }
        }
    }
    Out.StableSort([](MEntity A, MEntity B)
    {
        return A.GetComponent<ComponentType>().Order < B.GetComponent<ComponentType>().Order;
    });
}

void FTerrainPieces::GatherModifiers(MEntity Terrain, TArray<MEntity>& Out)
{
    GatherBelow<FTerrainModifierComponent>(Terrain, Out);
}

void FTerrainPieces::GatherVolumes(MEntity Terrain, TArray<MEntity>& Out)
{
    GatherBelow<FTerrainVolumeComponent>(Terrain, Out);
}

const int32* FTerrainPieces::FindOrder(MEntity Entity)
{
    if (const FTerrainModifierComponent* const Modifier = Entity.FindComponent<FTerrainModifierComponent>())
    {
        return &Modifier->Order;
    }
    const FTerrainVolumeComponent* const Volume = Entity.FindComponent<FTerrainVolumeComponent>();
    return Volume != nullptr ? &Volume->Order : nullptr;
}

int32* FTerrainPieces::FindOrderToEdit(MEntity Entity)
{
    if (FTerrainModifierComponent* const Modifier = Entity.FindComponentToEdit<FTerrainModifierComponent>())
    {
        return &Modifier->Order;
    }
    FTerrainVolumeComponent* const Volume = Entity.FindComponentToEdit<FTerrainVolumeComponent>();
    return Volume != nullptr ? &Volume->Order : nullptr;
}

void FTerrainPieces::AddOutlines(MEntity Entity, FColor Color, TArray<FDebugShape>& Out)
{
    const MEntity Terrain = Entity.IsValid() ? FindTerrain(Entity.GetParent()) : MEntity();
    const TSharedPtr<const FTerrainGround> Ground = FindGround(Terrain);
    if (!Ground.IsValid() || FindOrder(Entity) == nullptr)
    {
        return;
    }
    const FTransform Space = Terrain.ComputeWorldTransform();
    FTerrainAreaSource Source;
    Source.Space = Entity.ComputeWorldTransform().GetRelativeTo(Space);
    if (const FSplineComponent* const Spline = Entity.FindComponent<FSplineComponent>())
    {
        Source.Spline = MSplinePath(*Spline, Source.Space);
    }
    TArray<TArray<FVector>> Lines;
    const FTerrainModifierComponent* const Modifier = Entity.FindComponent<FTerrainModifierComponent>();
    const FTerrainVolumeComponent* const Volume = Entity.FindComponent<FTerrainVolumeComponent>();
    if (Volume != nullptr && Volume->Shape.Get() != nullptr)
    {
        Lines = Volume->Shape.Get()->GetOutlines(Source);
    }
    else if (Modifier != nullptr && Modifier->Area.Get() != nullptr)
    {
        // Flat lines go over the ground
        const FVector2 Cell = FTerrainSurface::GetCellSize(*Ground);
        for (const TArray<FVector2>& Flat : Modifier->Area.Get()->GetOutlines(Source))
        {
            TArray<FVector>& Line = Lines.Emplace();
            for (int32 Index = 0; Index < Flat.Num(); ++Index)
            {
                const FVector2 From = Flat[FMath::Max(Index - 1, 0)];
                const FVector2 Way = Flat[Index] - From;
                const int32 Steps = FMath::Clamp(static_cast<int32>(Way.Length() / (Cell.X * 2.0f)), 1, MostSteps);
                for (int32 Step = 1; Step <= Steps; ++Step)
                {
                    const FVector2 Point = From + Way * (static_cast<float>(Step) / static_cast<float>(Steps));
                    Line.Add(FVector(Point.X, Point.Y, FTerrainSurface::SampleHeight(*Ground, Point) + OutlineLift));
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
static FTerrainModifierComponent MakeRound(float Radius, float Falloff, float Height)
{
    FTerrainCircleArea Area;
    Area.Radius = Radius;
    FTerrainRaiseAction Raise;
    Raise.Height = Height;
    FTerrainModifierComponent Modifier;
    Modifier.Area = Area;
    Modifier.Falloff = Falloff;
    Modifier.Actions.Add(Raise);
    return Modifier;
}

void FTerrainPieces::RegisterPieces(MTerrainPieces& Pieces)
{
    FString Group = "Shape";
    const auto Add = [&Pieces, &Group](FStringView Name, FStringView Drawing, FStringView Description,
                         TFunction<void(MEntity, const FTerrainSpot&)> Fill, float Width = 0.0f)
    {
        FTerrainPieceDesc Desc;
        Desc.Id = FName::FromRuntime(Name);
        Desc.Group = Group;
        Desc.Name = FString(Name);
        Desc.Drawing = FString(Drawing);
        Desc.Description = FString(Description);
        Desc.Width = Width;
        Desc.Fill = MoveTemp(Fill);
        Pieces.Register(MoveTemp(Desc));
    };
    Add("Hill", "M 2 19 C 7 19 7 7 12 7 C 17 7 17 19 22 19 Z",
        "A round hill. Its Radius, Falloff and Height are in its details",
        [](MEntity Entity, const FTerrainSpot&)
        {
            Entity.AddComponent(MakeRound(300.0f, 2500.0f, 800.0f));
        });
    Add("Mountain", "M 2 20 L 9.5 4 L 14 13 L 16.5 9 L 22 20 Z M 6.5 10.5 L 9 12.5 L 12.5 10",
        "A mountain with ridges, its steep ground painted with rock where the terrain has such a surface",
        [](MEntity Entity, const FTerrainSpot& Spot)
        {
            FTerrainModifierComponent Modifier = MakeRound(600.0f, 7000.0f, 4500.0f);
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
    Add("Hollow", "M 2 7 C 7 7 7 18 12 18 C 17 18 17 7 22 7",
        "A round hollow in the ground",
        [](MEntity Entity, const FTerrainSpot&)
        {
            Entity.AddComponent(MakeRound(500.0f, 1500.0f, -500.0f));
        });
    Add("Flat Ground", "M 2 19 L 6 10 L 18 10 L 22 19 Z",
        "A flat place, such as for a house, as high as where you click",
        [](MEntity Entity, const FTerrainSpot&)
        {
            FTerrainModifierComponent Modifier;
            Modifier.Area = FTerrainBoxArea();
            Modifier.Actions.Add(FTerrainFlattenAction());
            Modifier.Falloff = 600.0f;
            Entity.AddComponent(Modifier);
        });
    Add("Hills Everywhere", "M 2 14 C 4 7 7 7 9 13 C 11 6 15 6 17 13 C 18.5 9 20.5 9 22 13 M 2 20 L 22 20",
        "Rolling hills over the whole terrain",
        [](MEntity Entity, const FTerrainSpot&)
        {
            FTerrainNoiseAction Hills;
            Hills.Height = 500.0f;
            Hills.Noise.Scale = 7000.0f;
            Hills.Noise.Octaves = 5;
            FTerrainModifierComponent Modifier;
            Modifier.Area = FTerrainWholeArea();
            Modifier.Actions.Add(Hills);
            Entity.AddComponent(Modifier);
        });
    Add("Road", "M 8 3 L 3 21 M 16 3 L 21 21 M 12 4 L 12 6 M 12 11 L 12 13 M 12 18 L 12 20",
        "A road that you draw point by point. It evens out the ground under it",
        [](MEntity Entity, const FTerrainSpot& Spot)
        {
            FTerrainModifierComponent Modifier;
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
    const auto Make = [](const auto& Shape, MEntity Terrain)
    {
        FTerrainVolumeComponent Volume;
        Volume.Shape = Shape;
        Volume.Surface = FindSurface(Terrain, RockNames);
        return Volume;
    };
    Add("Tunnel", "M 3 20 L 3 12 C 3 0.5 21 0.5 21 12 L 21 20 Z M 8 20 L 8 14 C 8 8.5 16 8.5 16 14 L 16 20",
        "A tunnel that you draw point by point: click one side of a hill, then the other. The points are its floor",
        [Make](MEntity Entity, const FTerrainSpot& Spot)
        {
            Entity.AddComponent(Make(FTerrainTunnelShape(), Spot.Terrain));
        },
        400.0f);
    Add("Cave", "M 2 20 L 5 10 L 11 4 L 18 7 L 22 20 Z M 8 20 C 8 10 16 10 16 20",
        "A cave around where you click. Click a slope, so that it opens there",
        [Make](MEntity Entity, const FTerrainSpot& Spot)
        {
            Entity.AddComponent(Make(FTerrainCaveShape(), Spot.Terrain));
        });
    Add("Arch", "M 2 20 C 2 0.5 22 0.5 22 20 L 17 20 C 17 7.5 7 7.5 7 20 Z",
        "A bow of rock that stands where you click",
        [Make](MEntity Entity, const FTerrainSpot& Spot)
        {
            FTerrainVolumeComponent Volume = Make(FTerrainArchShape(), Spot.Terrain);
            Volume.Use = ETerrainVolumeUse::Add;
            Volume.Blend = 200.0f;
            Entity.AddComponent(Volume);
        });
    Add("Cellar", "M 2 7 L 6 7 L 6 19 L 18 19 L 18 7 L 22 7 M 6 15 L 9 15 L 9 19",
        "A room with straight walls that you click into the ground",
        [Make](MEntity Entity, const FTerrainSpot& Spot)
        {
            FTerrainVolumeComponent Volume = Make(FTerrainBoxShape(), Spot.Terrain);
            Volume.Blend = 0.0f;
            Volume.Roughness = 0.0f;
            Entity.AddComponent(Volume);
        });
}

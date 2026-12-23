#include "WaterPieces/Library/FWaterPieces.h"

#include "Terrain/Components/TerrainModifierComponents.h"
#include "TerrainPieces/Library/FTerrainPieces.h"
#include "TerrainPieces/MTerrainPieces.h"
#include "Water/Components/WaterComponents.h"
#include "World/MWorld.h"

/** The names that say a surface suits the bed and the shore of water */
static constexpr FStringView BedNames[] = {"Sand", "Pebble", "Gravel", "Mud"};

/** How far down a slope a waterfall looks for the ground that it lands on, and in what steps, in centimeters */
static constexpr float FarthestLanding = 3000.0f;
static constexpr float LandingStep = 50.0f;

/** The steepness past which the ground in front of a waterfall still falls */
static constexpr float LandingSlope = 0.6f;

/** Paints the bed of water with a surface that suits it, when Terrain has one */
static void PaintBed(FTerrainModifierComponent& Modifier, MEntity Terrain, float Ragged)
{
    if (const int32 Surface = FTerrainPieces::FindSurface(Terrain, BedNames); Surface > 0)
    {
        FTerrainPaintAction Paint;
        Paint.Surface = Surface;
        Paint.Ragged = Ragged;
        Modifier.Actions.Add(Paint);
    }
}

/** A modifier over Area that takes away what is higher and digs a bed Depth deep, Bank from the edge */
template <typename AreaType>
static FTerrainModifierComponent MakeBed(const AreaType& Area, float Depth, float Bank, float Falloff)
{
    // It fills up nothing, so a river that ends in a lake leaves the lake's bed as it is
    FTerrainFlattenAction Flatten;
    Flatten.bFill = false;
    FTerrainCarveAction Carve;
    Carve.Depth = Depth;
    Carve.Bank = Bank;
    FTerrainModifierComponent Modifier;
    Modifier.Area = Area;
    Modifier.Actions.Add(Flatten);
    Modifier.Actions.Add(Carve);
    Modifier.Falloff = Falloff;
    return Modifier;
}

void FWaterPieces::RegisterPieces(MTerrainPieces& Pieces)
{
    const auto Add = [&Pieces](FStringView Name, FStringView Drawing, FStringView Description,
                         void (*Fill)(MEntity, const FTerrainSpot&), float Width, bool bClosed, bool bFacesDownhill)
    {
        FTerrainPieceDesc Desc;
        Desc.Id = FName::FromRuntime(Name);
        Desc.Group = "Water";
        Desc.Name = FString(Name);
        Desc.Drawing = FString(Drawing);
        Desc.Description = FString(Description);
        Desc.Width = Width;
        Desc.bClosed = bClosed;
        Desc.bFacesDownhill = bFacesDownhill;
        Desc.Fill = Fill;
        Pieces.Register(MoveTemp(Desc));
    };
    Add("River", "M 8 3 C 1 9 14 13 6 21 M 17 3 C 10 9 23 13 15 21",
        "A river that you draw point by point, from its spring down. It digs its own bed",
        FillRiver, 700.0f, false, false);
    Add("Lake", "M 2 13 C 2 5 22 5 22 13 C 22 21 2 21 2 13 Z M 7 13.5 C 9 11 10 16 12 13.5 C 14 11 15 16 17 13.5",
        "A lake whose shore you draw point by point. It digs its own bed", FillLake, 400.0f, true,
        false);
    Add("Ocean", "M 2 7 C 5 3 7 11 12 7 C 17 3 19 11 22 7 M 2 13 C 5 9 7 17 12 13 C 17 9 19 17 22 13 M 2 19 C 5 15 7 23 12 19 C 17 15 19 23 22 19",
        "Water for 10 km in every direction, as high as where you click", FillOcean, 0.0f, false, false);
    Add("Waterfall", "M 2 4 L 12 4 C 17 4 19 6 19 11 L 19 16 M 2 9 L 9 9 C 13 9 14 10 14 14 L 14 16 M 9 21 C 11 18.5 13 22.5 15.5 20.5 C 18 18.5 20 22.5 22 20.5",
        "Water that falls off the edge where you click, down the slope", FillWaterfall,
        0.0f, false, true);
}

void FWaterPieces::FillLake(MEntity Entity, const FTerrainSpot& Spot)
{
    // Its bank can lie below the surface where the ground does, so there it also fills up
    FTerrainModifierComponent Modifier = MakeBed(FTerrainInsideArea(), 500.0f, 1200.0f, 1200.0f);
    Modifier.Actions[0] = FTerrainFlattenAction();
    PaintBed(Modifier, Spot.Terrain, 200.0f);
    Entity.AddComponent(Modifier);
    FWaterComponent Water;
    Water.Body = FWaterLake();
    Water.Level = -50.0f;
    Entity.AddComponent(Water);
}

void FWaterPieces::FillRiver(MEntity Entity, const FTerrainSpot& Spot)
{
    FTerrainSplineArea Area;
    Area.Extra = 250.0f;
    FTerrainModifierComponent Modifier = MakeBed(Area, 220.0f, 350.0f, 800.0f);
    PaintBed(Modifier, Spot.Terrain, 120.0f);
    Entity.AddComponent(Modifier);
    FWaterRiver River;
    River.Extra = 150.0f;
    FWaterComponent Water;
    Water.Body = River;
    Water.Level = -70.0f;
    Water.Color = FColor(44, 90, 76);
    Water.Look.Clearness = 180.0f;
    Water.Look.WaveHeight = 6.0f;
    Water.Look.WaveLength = 220.0f;
    Water.Look.Flow = 180.0f;
    Entity.AddComponent(Water);
}

void FWaterPieces::FillOcean(MEntity Entity, const FTerrainSpot&)
{
    FWaterRectangle Rectangle;
    Rectangle.Size = FVector2(2.0e6f, 2.0e6f);
    FWaterComponent Water;
    Water.Body = Rectangle;
    Water.Color = FColor(14, 58, 74);
    Water.Look.Clearness = 700.0f;
    Water.Look.WaveHeight = 25.0f;
    Water.Look.WaveLength = 1200.0f;
    Water.Look.Foam = 40.0f;
    Entity.AddComponent(Water);
}

void FWaterPieces::FillWaterfall(MEntity Entity, const FTerrainSpot& Spot)
{
    // Down the slope until the ground is nearly level again
    FVector Down(Spot.Normal.X, Spot.Normal.Y, 0.0f);
    Down = Down.Length() > 1.0e-3f ? Down.GetSafeNormal() : FVector::Forward();
    float Lowest = Spot.Point.Z;
    for (float Along = LandingStep; Along <= FarthestLanding; Along += LandingStep)
    {
        const FVector Point = Spot.Point + Down * Along;
        const TOptional<FTerrainSpot> Next = FTerrainPieces::FindSpot(Spot.Terrain, FVector2(Point.X, Point.Y));
        if (!Next.IsSet() || Next->Point.Z > Lowest)
        {
            break;
        }
        const bool bLanded = Lowest - Next->Point.Z < LandingSlope * LandingStep && Spot.Point.Z - Lowest > LandingStep;
        Lowest = Next->Point.Z;
        if (bLanded)
        {
            break;
        }
    }
    FWaterFall Fall;
    Fall.Drop = FMath::Max(Spot.Point.Z - Lowest, 200.0f);
    Fall.Speed = 300.0f;
    FWaterComponent Water;
    Water.Body = Fall;
    Water.Color = FColor(143, 181, 179);
    Water.Look.Clearness = 60.0f;
    Water.Look.WaveHeight = 6.0f;
    Water.Look.WaveLength = 120.0f;
    Water.Look.Flow = 900.0f;
    Water.Look.Foam = 10.0f;
    Entity.AddComponent(Water);
}

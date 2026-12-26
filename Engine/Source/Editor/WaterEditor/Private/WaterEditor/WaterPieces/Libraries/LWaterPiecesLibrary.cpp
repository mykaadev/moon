#include "WaterEditor/WaterPieces/Libraries/LWaterPiecesLibrary.h"

#include "Terrain/Components/CTerrainModifierComponent.h"
#include "TerrainEditor/TerrainPieces/Libraries/LTerrainPiecesLibrary.h"
#include "TerrainEditor/TerrainPieces/Registries/MTerrainPieceRegistry.h"
#include "Water/Components/CWaterComponent.h"
#include "World/Objects/MWorld.h"

/** The names that say a surface suits the bed and the shore of water */
static constexpr FStringView BedNames[] = {"Sand", "Pebble", "Gravel", "Mud"};

/** How far down a slope a waterfall looks for the ground that it lands on, and in what steps, in centimeters */
static constexpr float FarthestLanding = 3000.0f;
static constexpr float LandingStep = 50.0f;

/** The steepness past which the ground in front of a waterfall still falls */
static constexpr float LandingSlope = 0.6f;

/** Paints the bed of water with a surface that suits it, when Terrain has one */
static void PaintBed(CTerrainModifierComponent& Modifier, FEntity Terrain, float Ragged)
{
    if (const int32 Surface = LTerrainPiecesLibrary::FindSurface(Terrain, BedNames); Surface > 0)
    {
        FTerrainPaintAction Paint;
        Paint.Surface = Surface;
        Paint.Ragged = Ragged;
        Modifier.Actions.Add(Paint);
    }
}

/** A modifier over Area that takes away what is higher and digs a bed Depth deep, Bank from the edge */
template <typename AreaType>
static CTerrainModifierComponent MakeBed(const AreaType& Area, float Depth, float Bank, float Falloff)
{
    // It fills up nothing, so a river that ends in a lake leaves the lake's bed as it is
    FTerrainFlattenAction Flatten;
    Flatten.bFill = false;
    FTerrainCarveAction Carve;
    Carve.Depth = Depth;
    Carve.Bank = Bank;
    CTerrainModifierComponent Modifier;
    Modifier.Area = Area;
    Modifier.Actions.Add(Flatten);
    Modifier.Actions.Add(Carve);
    Modifier.Falloff = Falloff;
    return Modifier;
}

void LWaterPiecesLibrary::RegisterPieces(MTerrainPieceRegistry& Pieces)
{
    const auto Add = [&Pieces](FStringView Name, FUIIcon Icon, FStringView Description,
                         void (*Fill)(FEntity, const FTerrainSpot&), float Width, bool bClosed, bool bFacesDownhill)
    {
        FTerrainPieceDesc Desc;
        Desc.Id = FName::FromRuntime(Name);
        Desc.Group = "Water";
        Desc.Name = FString(Name);
        Desc.Icon = Icon;
        Desc.Description = FString(Description);
        Desc.Width = Width;
        Desc.bClosed = bClosed;
        Desc.bFacesDownhill = bFacesDownhill;
        Desc.Fill = Fill;
        Pieces.Register(MoveTemp(Desc));
    };
    Add("River", "WaterEditor.River",
        "A river that you draw point by point, from its spring down. It digs its own bed",
        FillRiver, 700.0f, false, false);
    Add("Lake", "WaterEditor.Lake",
        "A lake whose shore you draw point by point. It digs its own bed", FillLake, 400.0f, true,
        false);
    Add("Ocean", "WaterEditor.Ocean",
        "Water for 10 km in every direction, as high as where you click", FillOcean, 0.0f, false, false);
    Add("Waterfall", "WaterEditor.Waterfall",
        "Water that falls off the edge where you click, down the slope", FillWaterfall,
        0.0f, false, true);
}

void LWaterPiecesLibrary::FillLake(FEntity Entity, const FTerrainSpot& Spot)
{
    // Its bank can lie below the surface where the ground does, so there it also fills up
    CTerrainModifierComponent Modifier = MakeBed(FTerrainInsideArea(), 500.0f, 1200.0f, 1200.0f);
    Modifier.Actions[0] = FTerrainFlattenAction();
    PaintBed(Modifier, Spot.Terrain, 200.0f);
    Entity.AddComponent(Modifier);
    CWaterComponent Water;
    Water.Body = FWaterLake();
    Water.Level = -50.0f;
    Entity.AddComponent(Water);
}

void LWaterPiecesLibrary::FillRiver(FEntity Entity, const FTerrainSpot& Spot)
{
    FTerrainSplineArea Area;
    Area.Extra = 250.0f;
    CTerrainModifierComponent Modifier = MakeBed(Area, 220.0f, 350.0f, 800.0f);
    PaintBed(Modifier, Spot.Terrain, 120.0f);
    Entity.AddComponent(Modifier);
    FWaterRiver River;
    River.Extra = 150.0f;
    CWaterComponent Water;
    Water.Body = River;
    Water.Level = -70.0f;
    Water.Color = FColor(44, 90, 76);
    Water.Look.Clearness = 180.0f;
    Water.Look.WaveHeight = 6.0f;
    Water.Look.WaveLength = 220.0f;
    Water.Look.Flow = 180.0f;
    Entity.AddComponent(Water);
}

void LWaterPiecesLibrary::FillOcean(FEntity Entity, const FTerrainSpot&)
{
    FWaterRectangle Rectangle;
    Rectangle.Size = FVector2(2.0e6f, 2.0e6f);
    CWaterComponent Water;
    Water.Body = Rectangle;
    Water.Color = FColor(14, 58, 74);
    Water.Look.Clearness = 700.0f;
    Water.Look.WaveHeight = 25.0f;
    Water.Look.WaveLength = 1200.0f;
    Water.Look.Foam = 40.0f;
    Entity.AddComponent(Water);
}

void LWaterPiecesLibrary::FillWaterfall(FEntity Entity, const FTerrainSpot& Spot)
{
    // Down the slope until the ground is nearly level again
    FVector Down(Spot.Normal.X, Spot.Normal.Y, 0.0f);
    Down = Down.Length() > 1.0e-3f ? Down.GetSafeNormal() : FVector::Forward();
    float Lowest = Spot.Point.Z;
    for (float Along = LandingStep; Along <= FarthestLanding; Along += LandingStep)
    {
        const FVector Point = Spot.Point + Down * Along;
        const TOptional<FTerrainSpot> Next = LTerrainPiecesLibrary::FindSpot(Spot.Terrain, FVector2(Point.X, Point.Y));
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
    Fall.Drop = LMathLibrary::Max(Spot.Point.Z - Lowest, 200.0f);
    Fall.Speed = 300.0f;
    CWaterComponent Water;
    Water.Body = Fall;
    Water.Color = FColor(143, 181, 179);
    Water.Look.Clearness = 60.0f;
    Water.Look.WaveHeight = 6.0f;
    Water.Look.WaveLength = 120.0f;
    Water.Look.Flow = 900.0f;
    Water.Look.Foam = 10.0f;
    Entity.AddComponent(Water);
}

#include "BlockoutEditor/BlockoutPanel/Libraries/LBlockoutDraftsLibrary.h"

#include "Blockout/Components/CBlockoutMeshComponent.h"
#include "Blockout/Libraries/LBlockoutSolidsLibrary.h"
#include "BlockoutEditor/BlockoutPanel/Libraries/LBlockoutEditsLibrary.h"
#include "Core/Math/Libraries/LPolygonsLibrary.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Objects/MWorld.h"

/** How near the first corner a click closes an outline, in pixels */
static constexpr float CloseReach = 12.0f;

/** The least that a shape covers and its least height, in centimeters */
static constexpr float SmallestSide = 0.5f;

/** How much a view must look aside of an axis to pull along it, as the squared sine of the angle between both */
static constexpr float SmallestAside = 0.2f;

/** How steep a face must be to be drawn on as a wall */
static constexpr float WallSteepness = 0.9f;

bool LBlockoutDraftsLibrary::HandleInput(FBlockoutPanelData& Data, IEditorContext& Editor, const FToolViewInput& Input)
{
    FBlockoutDraft& Draft = Data.Draft;
    Data.Next.Reset();
    LUILibrary::HoldShortcut("Esc");
    if (LUILibrary::IsShortcutPressed("Esc", true))
    {
        // First the shape goes, then the tool
        Data.Action = Draft.Stage == EBlockoutStage::None ? EBlockoutAction::Select : Data.Action;
        Draft = FBlockoutDraft();
        return true;
    }
    const float Grid = Input.bCtrl ? 0.0f : Data.Settings.Grid;
    if (Draft.Stage == EBlockoutStage::Height)
    {
        const FVector Corner = ToWorld(Draft.Ground, Draft.Corners.Last());
        if (!Draft.HeightStart.IsSet())
        {
            Draft.HeightAxis = GetPullAxis(Input, Draft.Ground.Up);
        }
        if (const TOptional<float> Height = FindAlong(Input, Corner, Draft.HeightAxis))
        {
            // The mouse may be a little beside the corner on the grid, which must not count as height
            if (!Draft.HeightStart.IsSet())
            {
                Draft.HeightStart = *Height;
            }

            // Straight at a wall, moving up pushes a cut into it, and pulls anything else out of it
            const bool bPush = Draft.HeightAxis != Draft.Ground.Up && Data.Result == EBlockoutResult::Cut;
            Draft.Height = Snap(*Height - *Draft.HeightStart, Grid) * (bPush ? -1.0f : 1.0f);
        }
        if (Input.bPressed && Input.bOver && LMathLibrary::Abs(Draft.Height) > SmallestSide)
        {
            LBlockoutEditsLibrary::Finish(Data, Editor);
            Draft = FBlockoutDraft();
        }
        return true;
    }
    if (Draft.Stage == EBlockoutStage::None)
    {
        const TOptional<FBlockoutGround> Ground = Input.bOver ? FindGround(Input) : TOptional<FBlockoutGround>();
        const TOptional<FVector2> Place = Ground.IsSet() ? FindPlace(*Ground, Input, Grid) : TOptional<FVector2>();
        if (!Place.IsSet())
        {
            return true;
        }
        Data.Next = ToWorld(*Ground, *Place);
        if (Input.bPressed)
        {
            Draft.Stage = EBlockoutStage::Ground;
            Draft.Ground = *Ground;
            Draft.Corners.Add(*Place);
            Data.bDraftHeld = true;
        }
        return true;
    }
    const TOptional<FVector2> Place = FindPlace(Draft.Ground, Input, Grid);
    if (Place.IsSet())
    {
        Data.Next = ToWorld(Draft.Ground, *Place);
    }
    if (Data.Action == EBlockoutAction::Shape)
    {
        // Both work: holding the button from corner to corner, and a click on each
        if (Place.IsSet())
        {
            Draft.Corners.SetNum(1);
            Draft.Corners.Add(*Place);
        }
        const bool bWide = Draft.Corners.Num() == 2 && LMathLibrary::Abs(Draft.Corners[1].X - Draft.Corners[0].X) > SmallestSide
            && LMathLibrary::Abs(Draft.Corners[1].Y - Draft.Corners[0].Y) > SmallestSide;
        if (bWide && (Input.bPressed || (Data.bDraftHeld && !Input.bHeld)))
        {
            StartHeight(Data);
        }
        Data.bDraftHeld = Input.bHeld;
        return true;
    }
    LUILibrary::HoldShortcut("Enter");
    const bool bOnFirst = Input.GetPixels(ToWorld(Draft.Ground, Draft.Corners[0])) < CloseReach;
    if (LUILibrary::IsShortcutPressed("Enter", true) || (Input.bPressed && Input.bOver && bOnFirst && Draft.Corners.Num() > 2))
    {
        if (Draft.Corners.Num() > 2 && !LPolygonsLibrary::CrossesItself(Draft.Corners)
            && LMathLibrary::Abs(LPolygonsLibrary::GetArea(Draft.Corners)) > SmallestSide)
        {
            StartHeight(Data);
            return true;
        }
        LUILibrary::Notify(EUINotify::Error, "The outline crosses itself or covers nothing.");
        return true;
    }
    if (Input.bPressed && Input.bOver && Place.IsSet() && Draft.Corners.Last() != *Place)
    {
        Draft.Corners.Add(*Place);
    }
    return true;
}

FBlockoutSolid LBlockoutDraftsLibrary::MakeSolid(const FBlockoutPanelData& Data, FVector& OutMiddle)
{
    const FBlockoutDraft& Draft = Data.Draft;
    const FBlockoutGround& Ground = Draft.Ground;
    FVector2 Low = Draft.Corners[0];
    FVector2 High = Low;
    for (const FVector2 Corner : Draft.Corners)
    {
        Low = FVector2(LMathLibrary::Min(Low.X, Corner.X), LMathLibrary::Min(Low.Y, Corner.Y));
        High = FVector2(LMathLibrary::Max(High.X, Corner.X), LMathLibrary::Max(High.Y, Corner.Y));
    }
    const FVector2 Middle = (Low + High) * 0.5f;
    OutMiddle = ToWorld(Ground, Middle);
    FVector X = Ground.X;
    FBlockoutSolid Solid;
    if (Data.Action == EBlockoutAction::Outline)
    {
        TArray<FVector2> Outline;
        for (const FVector2 Corner : Draft.Corners)
        {
            Outline.Add(Corner - Middle);
        }
        Solid = LBlockoutSolidsLibrary::MakePrism(Outline, Draft.Height);
    }
    else if (const FBlockoutForm* const Form = Data.Form.Get())
    {
        // X goes along the longer side, from the first corner to the second, so ramps rise the way they are drawn
        const FVector2 Way = Draft.Corners.Last() - Draft.Corners[0];
        FVector Size(High.X - Low.X, High.Y - Low.Y, LMathLibrary::Abs(Draft.Height));
        if (LMathLibrary::Abs(Way.Y) > LMathLibrary::Abs(Way.X))
        {
            X = Ground.Y * (Way.Y < 0.0f ? -1.0f : 1.0f);
            Swap(Size.X, Size.Y);
        }
        else
        {
            X = Ground.X * (Way.X < 0.0f ? -1.0f : 1.0f);
        }
        Solid = Form->Make(Size);
        for (FVector& Point : Solid.Points)
        {
            Point.Z += LMathLibrary::Min(Draft.Height, 0.0f);
        }
    }
    const FVector Y = FVector::CrossProduct(Ground.Up, X);
    const FQuat Back = Ground.Rotation.Inverse();
    for (FVector& Point : Solid.Points)
    {
        const FVector Turned = Back.RotateVector(X * Point.X + Y * Point.Y + Ground.Up * Point.Z);

        // To a hundredth of a millimeter, so that sides stay straight numbers after a turn
        Point = FVector(LMathLibrary::Round(Turned.X * 1000.0f), LMathLibrary::Round(Turned.Y * 1000.0f), LMathLibrary::Round(Turned.Z * 1000.0f)) * 0.001f;
    }
    return Solid;
}

TOptional<FVector2> LBlockoutDraftsLibrary::FindPlace(const FBlockoutGround& Ground, const FToolViewInput& Input, float Grid)
{
    const float Along = FVector::DotProduct(Input.RayDirection, Ground.Up);
    if (LMathLibrary::Abs(Along) < 1.0e-4f)
    {
        return {};
    }
    const float Distance = FVector::DotProduct(Ground.Origin - Input.RayStart, Ground.Up) / Along;
    if (Distance < 0.0f)
    {
        return {};
    }
    const FVector Off = Input.RayStart + Input.RayDirection * Distance - Ground.Origin;
    return FVector2(Snap(FVector::DotProduct(Off, Ground.X), Grid), Snap(FVector::DotProduct(Off, Ground.Y), Grid));
}

FVector LBlockoutDraftsLibrary::ToWorld(const FBlockoutGround& Ground, FVector2 Place)
{
    return Ground.Origin + Ground.X * Place.X + Ground.Y * Place.Y;
}

TOptional<float> LBlockoutDraftsLibrary::FindAlong(const FToolViewInput& Input, const FVector& Point, const FVector& Axis)
{
    const float Same = FVector::DotProduct(Axis, Input.RayDirection);
    const float Apart = 1.0f - Same * Same;
    if (Apart < 1.0e-3f)
    {
        return {};
    }
    const FVector Off = Point - Input.RayStart;
    return (Same * FVector::DotProduct(Input.RayDirection, Off) - FVector::DotProduct(Axis, Off)) / Apart;
}

FVector LBlockoutDraftsLibrary::GetPullAxis(const FToolViewInput& Input, const FVector& Axis)
{
    const float Same = FVector::DotProduct(Axis, Input.RayDirection);
    if (1.0f - Same * Same >= SmallestAside)
    {
        return Axis;
    }
    const FVector Up = LMathLibrary::Abs(Input.RayDirection.Z) > 0.9f ? FVector::Forward() : FVector::Up();
    return (Up - Input.RayDirection * FVector::DotProduct(Up, Input.RayDirection)).GetSafeNormal();
}

float LBlockoutDraftsLibrary::Snap(float Value, float Grid)
{
    return Grid > 0.0f ? LMathLibrary::Round(Value / Grid) * Grid : Value;
}

TOptional<FBlockoutGround> LBlockoutDraftsLibrary::FindGround(const FToolViewInput& Input)
{
    const TOptional<FToolViewHit> Hit = Input.FindHit();
    if (!Hit.IsSet())
    {
        return {};
    }
    FBlockoutGround Ground;
    Ground.Origin = FVector(0.0f, 0.0f, Hit->Location.Z);
    const FEntity Entity = LBlockoutEditsLibrary::FindMesh(Hit->Entity);
    if (!Entity.IsValid())
    {
        return Ground;
    }
    const FBlockoutSolid& Solid = Entity.GetComponent<CBlockoutMeshComponent>().Solid;
    const FTransform Space = Entity.ComputeWorldTransform();
    const TOptional<FBlockoutHit> Face = LBlockoutEditsLibrary::FindFace(Entity, Input);
    if (!Face.IsSet())
    {
        return Ground;
    }

    // On a blockout mesh, a shape can stand on every face. A mesh that is turned brings its own grid along
    const bool bTurned = !Space.Rotation.Equals(FQuat::Identity(), 1.0e-4f);
    Ground.Entity = Entity;
    Ground.Rotation = Space.Rotation;
    Ground.Up = LBlockoutSolidsLibrary::GetWorldNormal(Solid, Face->Face, Space);
    const FVector Normal = Space.Rotation.Inverse().RotateVector(Ground.Up);
    const FVector Side = LMathLibrary::Abs(Normal.Z) > WallSteepness ? FVector::CrossProduct(FVector::Right(), Normal)
                                                             : FVector::CrossProduct(FVector::Up(), Normal);
    Ground.X = Space.Rotation.RotateVector(Side.GetSafeNormal());
    Ground.Y = FVector::CrossProduct(Ground.Up, Ground.X);
    const FVector Grid = bTurned ? Space.TransformPosition(Solid.Points[0]) : FVector();
    Ground.Origin = Grid + Ground.Up * FVector::DotProduct(Hit->Location - Grid, Ground.Up);
    if (!bTurned)
    {
        // The place of a face exactly, not as near as a sight line says it
        const FVector Corner = Space.TransformPosition(Solid.Points[Solid.Faces[Face->Face].Corners[0]]);
        Ground.Origin = Ground.Up * FVector::DotProduct(Corner, Ground.Up);
    }
    return Ground;
}

void LBlockoutDraftsLibrary::StartHeight(FBlockoutPanelData& Data)
{
    Data.Draft.Stage = EBlockoutStage::Height;
    Data.Draft.HeightStart.Reset();
    Data.Draft.Height = 0.0f;
}

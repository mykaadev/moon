#include "TerrainEditor/TerrainPanel/Libraries/LTerrainStrokesLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "Terrain/Components/CTerrainComponent.h"
#include "Terrain/Libraries/LTerrainBrushesLibrary.h"
#include "Terrain/Libraries/LTerrainSurfaceLibrary.h"
#include "Terrain/Libraries/LTerrainVolumesLibrary.h"
#include "Terrain/Subsystems/STerrainSculptsSubsystem.h"
#include "Terrain/Subsystems/STerrainSubsystem.h"
#include "TerrainEditor/TerrainPanel/Modes/MTerrainMode.h"
#include "TerrainEditor/TerrainPanel/Tools/MTerrainTool.h"
#include "TerrainEditor/TerrainPieces/Libraries/LTerrainPiecesLibrary.h"
#include "TerrainEditor/TerrainPieces/Registries/MTerrainPieceRegistry.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Debug/Types/DebugTypes.h"
#include "World/Objects/MWorld.h"

/** The longest frame that a stroke works for, in seconds, so a hitch digs no pit */
static constexpr float LongestFrame = 0.1f;

/** How far a sight line looks for ground, in centimeters */
static constexpr float FarthestGround = 1.0e8f;

/** The corners of the ring that shows the brush, and how far it floats above the ground, in centimeters */
static constexpr int32 RingCorners = 64;
static constexpr float RingLift = 4.0f;

/** The side of the mark that shows where a piece goes, in pixels */
static constexpr float PlaceMark = 14.0f;

/** How often a place is moved along the sight line to find the ground under something */
static constexpr int32 GroundTries = 8;

bool LTerrainStrokesLibrary::HandleInput(FTerrainPanelData& Data, IEditorContext& Editor, const FToolViewInput& Input)
{
    const bool bPressed = Input.bHeld && !Data.bWasHeld;
    Data.bWasHeld = Input.bHeld;
    const bool bStroking = Data.Stroke.Terrain.IsValid();
    if (!IsOn(Editor) || Editor.IsPlaying())
    {
        if (!IsOn(Editor))
        {
            Data.Piece = FName();
        }
        End(Data, Editor);
        Data.Hover.Reset();
        return false;
    }
    if (!Data.Piece.IsEmpty())
    {
        End(Data, Editor);
        HandlePlacing(Data, Editor, Input, bPressed);
        return true;
    }
    if (bStroking && !Input.bHeld)
    {
        End(Data, Editor);
    }
    else if (bStroking)
    {
        // Esc takes the stroke back, and does nothing else meanwhile
        LUILibrary::HoldShortcut("Esc");
        if (LUILibrary::IsShortcutPressed("Esc", true))
        {
            Cancel(Data, Editor);
            return true;
        }
    }
    Data.Hover = Input.bOver || bStroking ? FindSpot(Editor, Input) : TOptional<FTerrainSpot>();
    if (!Data.Hover.IsSet() || Data.Hover->bOnWall)
    {
        Data.Hover.Reset();

        // Beside the ground and on the walls of caves, a click still selects, and a stroke waits for the ground to come back
        return bStroking;
    }
    if (bPressed && Input.bOver && !bStroking)
    {
        if (const TResult<void> Begun = Begin(Data, Editor, *Data.Hover); Begun.IsError())
        {
            LUILibrary::Notify(EUINotify::Error, Begun.GetError().Message);
        }
    }
    if (Data.Stroke.Terrain.IsValid() && Data.Hover->Terrain == Data.Stroke.Terrain)
    {
        // Shift turns a push around, as in other editors
        FTerrainBrush Brush = Data.Brush;
        if (Input.bShift && Brush.Kind == ETerrainBrush::Raise)
        {
            Brush.Kind = ETerrainBrush::Lower;
        }
        else if (Input.bShift && Brush.Kind == ETerrainBrush::Lower)
        {
            Brush.Kind = ETerrainBrush::Raise;
        }
        else if (Input.bShift && Brush.Kind == ETerrainBrush::Paint)
        {
            Brush.Kind = ETerrainBrush::Unpaint;
        }
        else if (Input.bShift && Brush.Kind == ETerrainBrush::Unpaint)
        {
            Brush.Kind = ETerrainBrush::Paint;
        }
        Continue(Data, Editor, Brush, Data.Hover->Point, LMathLibrary::Min(Input.DeltaTime, LongestFrame));
    }
    return true;
}

void LTerrainStrokesLibrary::HandlePlacing(
    FTerrainPanelData& Data, IEditorContext& Editor, const FToolViewInput& Input, bool bPressed)
{
    LUILibrary::HoldShortcut("Esc");
    if (LUILibrary::IsShortcutPressed("Esc", true))
    {
        SetOn(Data, Editor, false);
        return;
    }
    Data.Hover = Input.bOver ? FindSpot(Editor, Input) : TOptional<FTerrainSpot>();
    if (!bPressed || !Data.Hover.IsSet())
    {
        return;
    }
    const FTerrainPieceDesc* const Desc =
        Editor.GetApplication().GetRegistries().GetRegistry<MTerrainPieceRegistry>().FindDesc(Data.Piece);
    SetOn(Data, Editor, false);
    if (Desc == nullptr)
    {
        return;
    }
    if (const TResult<FEntity> Placed = LTerrainPiecesLibrary::Place(Editor, *Desc, *Data.Hover); Placed.IsError())
    {
        LUILibrary::Notify(EUINotify::Error, Placed.GetError().Message);
    }
    Data.Hover.Reset();
}

bool LTerrainStrokesLibrary::IsOn(const IEditorContext& Editor)
{
    return Editor.GetViewTool() == MTerrainTool::ToolId;
}

void LTerrainStrokesLibrary::SetOn(FTerrainPanelData& Data, IEditorContext& Editor, bool bOn)
{
    Data.Piece = FName();
    if (bOn && Editor.GetMode() != MTerrainMode::ModeId)
    {
        Editor.SetMode(MTerrainMode::ModeId);
    }
    if (bOn || IsOn(Editor))
    {
        Editor.SetViewTool(bOn ? MTerrainTool::ToolId : FName());
    }
}

TOptional<FVector> LTerrainStrokesLibrary::FindGroundPlace(FEntity Entity, const FToolViewHit& Hit, const FToolViewInput& Input)
{
    const FEntity Terrain = Hit.Entity.IsValid() && Hit.Entity.HasComponent<CGeneratedComponent>()
        ? LTerrainPiecesLibrary::FindTerrain(Hit.Entity)
        : FEntity();
    const STerrainSubsystem* const Terrains = Terrain.IsValid() ? Terrain.GetWorld()->FindSubsystem<STerrainSubsystem>() : nullptr;
    if (Terrains == nullptr)
    {
        return {};
    }

    // The ground without Entity can be higher or lower than what shows, so the place moves along the sight line to it
    const FTransform Space = Terrain.ComputeWorldTransform();
    FVector Point = Space.InverseTransformPosition(Hit.Location);
    const FVector Direction = Space.InverseTransformPosition(Hit.Location + Input.RayDirection) - Point;
    for (int32 Try = 0; Try < GroundTries; ++Try)
    {
        const TOptional<float> Height = Terrains->FindHeight(Terrain, FVector2(Point.X, Point.Y), Entity);
        if (!Height.IsSet())
        {
            return {};
        }
        const float Off = *Height - Point.Z;
        const bool bLevel = LMathLibrary::Abs(Direction.Z) < 0.05f * Direction.Length();
        if (LMathLibrary::Abs(Off) < 0.5f || bLevel || Try == GroundTries - 1)
        {
            Point.Z = *Height;
            break;
        }

        // Half of the way each time, so that a steep slope does not throw it back and forth
        Point = Point + Direction * (Off / Direction.Z * 0.7f);
    }

    // To a tenth of a millimeter, so that flat ground gives round heights
    const FVector Place = Space.TransformPosition(Point);
    return FVector(Place.X, Place.Y, LMathLibrary::Round(Place.Z * 100.0f) * 0.01f);
}

TResult<void> LTerrainStrokesLibrary::Begin(FTerrainPanelData& Data, IEditorContext& Editor, const FTerrainSpot& Spot)
{
    if (!LTerrainPiecesLibrary::FindGround(Spot.Terrain).IsValid())
    {
        return MakeError("The terrain has no ground to sculpt.");
    }
    const FString Title = FString::Format("{} {}", LTerrainBrushesLibrary::GetName(Data.Brush.Kind), Spot.Terrain.GetName());
    Editor.GetTransactions().Begin(Title, EChangeSource::Editor);
    FAssetId Sculpt = Spot.Terrain.GetComponent<CTerrainComponent>().Sculpt;
    if (!Sculpt.IsValid())
    {
        if (const TResult<void> Made = MakeAsset(Editor, Spot.Terrain); Made.IsError())
        {
            (void)Editor.GetTransactions().Cancel();
            return Made;
        }
        Sculpt = Spot.Terrain.GetComponent<CTerrainComponent>().Sculpt;
    }
    TResult<FTerrainGround> Ground = GetSculpts(Editor).GetGround(Spot.Terrain.GetComponent<CTerrainComponent>());
    if (Ground.IsError())
    {
        (void)Editor.GetTransactions().Cancel();
        return MakeError("The terrain cannot be sculpted. {}", Ground.GetError().Message);
    }
    FTerrainStroke Stroke;
    Stroke.Terrain = Spot.Terrain;
    Stroke.Sculpt = Sculpt;
    Stroke.Before = GetSculpts(Editor).Find(Sculpt);
    Stroke.Ground = Ground.StealValue();
    Stroke.Last = ToSculpted(Stroke, Spot.Point);
    Stroke.Start = Spot;
    Stroke.Start.Point = Stroke.Last;
    Stroke.Seed = ++Data.Strokes;
    Data.Stroke = MoveTemp(Stroke);
    return {};
}

void LTerrainStrokesLibrary::Continue(
    FTerrainPanelData& Data, IEditorContext& Editor, const FTerrainBrush& Brush, const FVector& Point, float Time)
{
    FTerrainStroke& Stroke = Data.Stroke;
    if (!Stroke.Terrain.IsValid() || Time <= 0.0f)
    {
        return;
    }
    const FVector Center = ToSculpted(Stroke, Point);
    FTerrainStamp Stamp;
    Stamp.Center = Center;
    Stamp.PlanePoint = Stroke.Start.Point;
    Stamp.PlaneNormal = Stroke.Start.Normal;
    Stamp.Time = Time;
    Stamp.Seed = Stroke.Seed;
    LTerrainBrushesLibrary::ApplyLine(Stroke.Ground, Brush, Stroke.Last, Stamp);
    Stroke.Last = Center;
    GetSculpts(Editor).Change(Stroke.Sculpt, *Stroke.Ground.Sculpt);
}

FVector LTerrainStrokesLibrary::ToSculpted(const FTerrainStroke& Stroke, const FVector& Point)
{
    const TSharedPtr<const FTerrainGround> Shown = LTerrainPiecesLibrary::FindGround(Stroke.Terrain);
    if (!Shown.IsValid() || !Shown->bModified)
    {
        return Point;
    }
    const FVector2 Place(Point.X, Point.Y);
    const float Below = LTerrainSurfaceLibrary::SampleHeight(*Shown, Place) - LTerrainSurfaceLibrary::SampleHeight(Stroke.Ground, Place);
    return Point - FVector(0.0f, 0.0f, Below);
}

void LTerrainStrokesLibrary::End(FTerrainPanelData& Data, IEditorContext& Editor)
{
    if (!Data.Stroke.Sculpt.IsValid())
    {
        return;
    }
    const FTerrainStroke Stroke = MoveTemp(Data.Stroke);
    Data.Stroke = FTerrainStroke();
    STerrainSculptsSubsystem* const Sculpts = &GetSculpts(Editor);
    MTransactions& Transactions = Editor.GetTransactions();
    if (!Transactions.IsOpen())
    {
        return;
    }

    // The sculpts share the tiles that did not change, so keeping both costs only what the stroke touched
    const auto MakeSetter = [Sculpts, Id = Stroke.Sculpt](TSharedPtr<const FTerrainSculpt> Sculpt)
    {
        return [Sculpts, Id, Sculpt]() -> TResult<void>
        {
            Sculpts->Change(Id, Sculpt.IsValid() ? *Sculpt : FTerrainSculpt());
            return Sculpts->Save(Id);
        };
    };
    FTransactionStep Step;
    Step.Undo = MakeSetter(Stroke.Before);
    Step.Redo = MakeSetter(Stroke.Ground.Sculpt);
    Transactions.AddStep(MoveTemp(Step));
    Transactions.End();
    if (const TResult<void> Saved = Sculpts->Save(Stroke.Sculpt); Saved.IsError())
    {
        LUILibrary::Notify(EUINotify::Error, FString::Format("The terrain's sculpt is not saved: {}", Saved.GetError().Message));
    }
}

void LTerrainStrokesLibrary::Cancel(FTerrainPanelData& Data, IEditorContext& Editor)
{
    if (!Data.Stroke.Sculpt.IsValid())
    {
        return;
    }

    // Nothing was written yet, so the sculpt only shows what it was; a new file stays, empty
    const FTerrainStroke Stroke = MoveTemp(Data.Stroke);
    Data.Stroke = FTerrainStroke();
    GetSculpts(Editor).Change(Stroke.Sculpt, Stroke.Before.IsValid() ? *Stroke.Before : FTerrainSculpt());
    if (Editor.GetTransactions().IsOpen())
    {
        (void)Editor.GetTransactions().Cancel();
    }
}

TOptional<FTerrainSpot> LTerrainStrokesLibrary::FindSpot(IEditorContext& Editor, const FToolViewInput& Input)
{
    TArray<FEntity> Terrains;
    if (const FEntity Selected = LTerrainPiecesLibrary::FindTerrain(Editor.GetSelection()); Selected.IsValid())
    {
        Terrains.Add(Selected);
    }
    else
    {
        Editor.GetShownWorld().Each<CTerrainComponent>([&Terrains](FEntity Entity, const CTerrainComponent&)
        {
            Terrains.Add(Entity);
        });
    }
    TOptional<FTerrainSpot> Best;
    float Nearest = FarthestGround;
    for (const FEntity Terrain : Terrains)
    {
        const TSharedPtr<const FTerrainGround> Ground = LTerrainPiecesLibrary::FindGround(Terrain);
        if (!Ground.IsValid())
        {
            continue;
        }

        // In the terrain's space, along a direction that keeps the world's lengths
        const FTransform Space = Terrain.ComputeWorldTransform();
        const FVector Start = Space.InverseTransformPosition(Input.RayStart);
        const FVector Direction = Space.InverseTransformPosition(Input.RayStart + Input.RayDirection) - Start;
        const TOptional<float> Distance = LTerrainSurfaceLibrary::Raycast(*Ground, Start, Direction, Nearest);
        if (!Distance.IsSet())
        {
            continue;
        }
        Nearest = *Distance;
        FTerrainSpot Spot;
        Spot.Terrain = Terrain;
        Spot.Point = Start + Direction * *Distance;
        const FVector2 Cell = LTerrainSurfaceLibrary::GetCellSize(*Ground);
        Spot.Normal = LTerrainBrushesLibrary::GetNormal(*Ground, Spot.Point, LMathLibrary::Max(Cell.X, Cell.Y) * 2.0f);
        if (Ground->Volumes.IsValid())
        {
            (void)LTerrainVolumesLibrary::Sample(*Ground, Spot.Point, Spot.bOnWall);
        }
        Best = Spot;
    }
    return Best;
}

void LTerrainStrokesLibrary::AddShapes(const FTerrainPanelData& Data, FColor Color, TArray<FDebugShape>& Out)
{
    const TSharedPtr<const FTerrainGround> Ground =
        Data.Hover.IsSet() ? LTerrainPiecesLibrary::FindGround(Data.Hover->Terrain) : TSharedPtr<const FTerrainGround>();
    if (!Ground.IsValid())
    {
        return;
    }
    const FTerrainSpot& Spot = *Data.Hover;
    const FTransform Space = Spot.Terrain.ComputeWorldTransform();
    if (!Data.Piece.IsEmpty())
    {
        FDebugShape& Mark = Out.Emplace();
        Mark.Type = EDebugShape::Point3D;
        Mark.From = Space.TransformPosition(Spot.Point);
        Mark.Thickness = PlaceMark;
        Mark.bOnTop = true;
        Mark.Color = Color;
        return;
    }
    const bool bUp = Data.Brush.Push == ETerrainPush::Up;

    // The outer ring is how far the brush reaches, the inner one where it starts to fade
    const FVector Normal = bUp ? FVector::Up() : Spot.Normal;
    const FVector Forward = LMathLibrary::Abs(Normal.X) < 0.9f ? FVector::Forward() : FVector::Right();
    const FVector Right = FVector::CrossProduct(Normal, Forward).GetSafeNormal();
    const FVector Ahead = FVector::CrossProduct(Right, Normal);
    for (const float Share : {1.0f, 1.0f - Data.Brush.Falloff})
    {
        if (Share <= 0.02f)
        {
            continue;
        }
        FVector Before;
        for (int32 Corner = 0; Corner <= RingCorners; ++Corner)
        {
            const float Angle = 2.0f * LMathLibrary::Pi * static_cast<float>(Corner) / static_cast<float>(RingCorners);
            const FVector Around = Ahead * LMathLibrary::Cos(Angle) + Right * LMathLibrary::Sin(Angle);
            FVector Point = Spot.Point + Around * (Data.Brush.Radius * Share);
            if (bUp)
            {
                Point.Z = LTerrainSurfaceLibrary::SampleHeight(*Ground, FVector2(Point.X, Point.Y));
            }
            Point = Space.TransformPosition(Point + Normal * RingLift);
            if (Corner > 0)
            {
                FDebugShape Line;
                Line.From = Before;
                Line.To = Point;
                Line.Thickness = Share == 1.0f ? 2.0f : 1.0f;
                Line.bOnTop = true;
                Line.Color = Share == 1.0f ? Color : Color.WithAlpha(120);
                Out.Add(MoveTemp(Line));
            }
            Before = Point;
        }
    }
}

STerrainSculptsSubsystem& LTerrainStrokesLibrary::GetSculpts(const IEditorContext& Editor)
{
    return Editor.GetApplication().GetSubsystem<STerrainSculptsSubsystem>();
}

TResult<void> LTerrainStrokesLibrary::MakeAsset(IEditorContext& Editor, FEntity Terrain)
{
    // Beside its height image, or in the Terrain folder
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Heights = Assets.FindAsset(Terrain.GetComponent<CTerrainComponent>().Heights);
    const FString Name = FString::Format("{} Sculpt", Terrain.GetName());
    const bool bBeside = Heights != nullptr && MAssetRegistry::CheckCanChange(*Heights).IsOk();
    const FString Folder = bBeside ? LPathLibrary::GetDirectory(Assets.GetDisplayPath(*Heights)) : FString("Content/Terrain");

    // The empty one that an undone or canceled first stroke left is used again
    for (const FAssetEntry& Entry : Assets.GetEntries(FTerrainAssetTypes::Sculpt))
    {
        const TSharedPtr<const FTerrainSculpt> Known =
            Assets.GetDisplayPath(Entry) == LPathLibrary::Combine(Folder, Name) ? GetSculpts(Editor).Find(Entry.Id)
                                                                         : TSharedPtr<const FTerrainSculpt>();
        if (Known.IsValid() && !Known->HasGrid())
        {
            Editor.GetTransactions().Modify(Terrain);
            Terrain.EditComponent<CTerrainComponent>().Sculpt = Entry.Id;
            return {};
        }
    }
    FCommandArguments Arguments;
    Arguments.SetArgument("name", Name);
    Arguments.SetArgument("type", FTerrainAssetTypes::Sculpt.GetText());
    Arguments.SetArgument("folder", Folder);
    const TOptional<FCommandResult> Made = Editor.RunCommand("asset.create", Arguments);
    if (!Made.IsSet())
    {
        return MakeError("No file can be made for the terrain's sculpt.");
    }
    Editor.GetTransactions().Modify(Terrain);
    Terrain.EditComponent<CTerrainComponent>().Sculpt = FAssetId(Made->Asset);
    return {};
}

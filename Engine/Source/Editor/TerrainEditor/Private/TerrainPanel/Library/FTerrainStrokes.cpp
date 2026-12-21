#include "TerrainPanel/Library/FTerrainStrokes.h"

#include "Application/MApplication.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommandArguments.h"
#include "Components/Data/Components.h"
#include "Debug/DebugTypes.h"
#include "EditorContext/MEditorContext.h"
#include "FileSystem/Library/FPath.h"
#include "Terrain/Components/TerrainComponents.h"
#include "Terrain/Library/FTerrainBrushes.h"
#include "Terrain/Library/FTerrainSurface.h"
#include "Terrain/MTerrain.h"
#include "Terrain/MTerrainSculpts.h"
#include "Transactions/MTransactions.h"
#include "UI/Widgets/SUI.h"
#include "World/MWorld.h"

/** The longest frame that a stroke works for, in seconds, so a hitch digs no pit */
static constexpr float LongestFrame = 0.1f;

/** How far a sight line looks for ground, in centimeters */
static constexpr float FarthestGround = 1.0e8f;

/** The corners of the ring that shows the brush, and how far it floats above the ground, in centimeters */
static constexpr int32 RingCorners = 64;
static constexpr float RingLift = 4.0f;

bool FTerrainStrokes::HandleInput(FTerrainPanelData& Data, MEditorContext& Editor, const FToolViewInput& Input)
{
    const bool bPressed = Input.bHeld && !Data.bWasHeld;
    Data.bWasHeld = Input.bHeld;
    const bool bStroking = Data.Stroke.Terrain.IsValid();
    if (!Data.bSculpting || Editor.IsPlaying())
    {
        End(Data, Editor);
        Data.Hover.Reset();
        return false;
    }
    if (bStroking && !Input.bHeld)
    {
        End(Data, Editor);
    }
    else if (bStroking)
    {
        // Esc takes the stroke back, and does nothing else meanwhile
        SUI::HoldShortcut("Esc");
        if (SUI::IsShortcutPressed("Esc", true))
        {
            Cancel(Data, Editor);
            return true;
        }
    }
    Data.Hover = Input.bOver || bStroking ? FindSpot(Editor, Input) : TOptional<FTerrainSpot>();
    if (!Data.Hover.IsSet())
    {
        // Beside the ground, a click still selects, and a stroke waits for the ground to come back
        return bStroking;
    }
    if (bPressed && Input.bOver && !bStroking)
    {
        if (const TResult<void> Begun = Begin(Data, Editor, *Data.Hover); Begun.IsError())
        {
            SUI::Notify(EUINotify::Error, Begun.GetError().Message);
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
        Continue(Data, Editor, Brush, Data.Hover->Point, FMath::Min(Input.DeltaTime, LongestFrame));
    }
    return true;
}

TResult<void> FTerrainStrokes::Begin(FTerrainPanelData& Data, MEditorContext& Editor, const FTerrainSpot& Spot)
{
    if (!FindGround(Spot.Terrain).IsValid())
    {
        return MakeError("The terrain has no ground to sculpt.");
    }
    const FString Title = FString::Format("{} {}", FTerrainBrushes::GetName(Data.Brush.Kind), Spot.Terrain.GetName());
    Editor.GetTransactions().Begin(Title, EChangeSource::Editor);
    FAssetId Sculpt = Spot.Terrain.GetComponent<FTerrainComponent>().Sculpt;
    if (!Sculpt.IsValid())
    {
        if (const TResult<void> Made = MakeAsset(Editor, Spot.Terrain); Made.IsError())
        {
            Editor.GetTransactions().Cancel();
            return Made;
        }
        Sculpt = Spot.Terrain.GetComponent<FTerrainComponent>().Sculpt;
    }
    TResult<FTerrainGround> Ground = GetSculpts(Editor).GetGround(Spot.Terrain.GetComponent<FTerrainComponent>());
    if (Ground.IsError())
    {
        Editor.GetTransactions().Cancel();
        return MakeError("The terrain cannot be sculpted. {}", Ground.GetError().Message);
    }
    FTerrainStroke Stroke;
    Stroke.Terrain = Spot.Terrain;
    Stroke.Sculpt = Sculpt;
    Stroke.Before = GetSculpts(Editor).Find(Sculpt);
    Stroke.Ground = Ground.StealValue();
    Stroke.Last = Spot.Point;
    Stroke.Start = Spot;
    Stroke.Seed = ++Data.Strokes;
    Data.Stroke = MoveTemp(Stroke);
    return {};
}

void FTerrainStrokes::Continue(
    FTerrainPanelData& Data, MEditorContext& Editor, const FTerrainBrush& Brush, const FVector& Point, float Time)
{
    FTerrainStroke& Stroke = Data.Stroke;
    if (!Stroke.Terrain.IsValid() || Time <= 0.0f)
    {
        return;
    }
    FTerrainStamp Stamp;
    Stamp.Center = Point;
    Stamp.PlanePoint = Stroke.Start.Point;
    Stamp.PlaneNormal = Stroke.Start.Normal;
    Stamp.Time = Time;
    Stamp.Seed = Stroke.Seed;
    FTerrainBrushes::ApplyLine(Stroke.Ground, Brush, Stroke.Last, Stamp);
    Stroke.Last = Point;
    GetSculpts(Editor).Change(Stroke.Sculpt, *Stroke.Ground.Sculpt);
}

void FTerrainStrokes::End(FTerrainPanelData& Data, MEditorContext& Editor)
{
    if (!Data.Stroke.Sculpt.IsValid())
    {
        return;
    }
    const FTerrainStroke Stroke = MoveTemp(Data.Stroke);
    Data.Stroke = FTerrainStroke();
    MTerrainSculpts* const Sculpts = &GetSculpts(Editor);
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
        SUI::Notify(EUINotify::Error, FString::Format("The terrain's sculpt is not saved: {}", Saved.GetError().Message));
    }
}

void FTerrainStrokes::Cancel(FTerrainPanelData& Data, MEditorContext& Editor)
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
        Editor.GetTransactions().Cancel();
    }
}

TOptional<FTerrainSpot> FTerrainStrokes::FindSpot(MEditorContext& Editor, const FToolViewInput& Input)
{
    TArray<MEntity> Terrains;
    if (const MEntity Selected = FindTerrain(Editor.GetSelection()); Selected.IsValid())
    {
        Terrains.Add(Selected);
    }
    else
    {
        Editor.GetShownWorld().Each<FTerrainComponent>([&Terrains](MEntity Entity, const FTerrainComponent&)
        {
            Terrains.Add(Entity);
        });
    }
    TOptional<FTerrainSpot> Best;
    float Nearest = FarthestGround;
    for (const MEntity Terrain : Terrains)
    {
        const TSharedPtr<const FTerrainGround> Ground = FindGround(Terrain);
        if (!Ground.IsValid())
        {
            continue;
        }

        // In the terrain's space, along a direction that keeps the world's lengths
        const FTransform Space = Terrain.ComputeWorldTransform();
        const FVector Start = Space.InverseTransformPosition(Input.RayStart);
        const FVector Direction = Space.InverseTransformPosition(Input.RayStart + Input.RayDirection) - Start;
        const TOptional<float> Distance = FTerrainSurface::Raycast(*Ground, Start, Direction, Nearest);
        if (!Distance.IsSet())
        {
            continue;
        }
        Nearest = *Distance;
        FTerrainSpot Spot;
        Spot.Terrain = Terrain;
        Spot.Point = Start + Direction * *Distance;
        const FVector2 Cell = FTerrainSurface::GetCellSize(*Ground);
        Spot.Normal = FTerrainBrushes::GetNormal(*Ground, Spot.Point, FMath::Max(Cell.X, Cell.Y) * 2.0f);
        Best = Spot;
    }
    return Best;
}

void FTerrainStrokes::AddShapes(const FTerrainPanelData& Data, FColor Color, TArray<FDebugShape>& Out)
{
    const TSharedPtr<const FTerrainGround> Ground =
        Data.Hover.IsSet() ? FindGround(Data.Hover->Terrain) : TSharedPtr<const FTerrainGround>();
    if (!Ground.IsValid())
    {
        return;
    }
    const FTerrainSpot& Spot = *Data.Hover;
    const FTransform Space = Spot.Terrain.ComputeWorldTransform();
    const bool bUp = Data.Brush.Push == ETerrainPush::Up;

    // The outer ring is how far the brush reaches, the inner one where it starts to fade
    const FVector Normal = bUp ? FVector::Up() : Spot.Normal;
    const FVector Forward = FMath::Abs(Normal.X) < 0.9f ? FVector::Forward() : FVector::Right();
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
            const float Angle = 2.0f * FMath::Pi * static_cast<float>(Corner) / static_cast<float>(RingCorners);
            const FVector Around = Ahead * FMath::Cos(Angle) + Right * FMath::Sin(Angle);
            FVector Point = Spot.Point + Around * (Data.Brush.Radius * Share);
            if (bUp)
            {
                Point.Z = FTerrainSurface::SampleHeight(*Ground, FVector2(Point.X, Point.Y));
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

MEntity FTerrainStrokes::FindTerrain(MEntity Entity)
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

TSharedPtr<const FTerrainGround> FTerrainStrokes::FindGround(MEntity Terrain)
{
    const MTerrain* const Terrains = Terrain.IsValid() ? Terrain.GetWorld()->FindSubsystem<MTerrain>() : nullptr;
    return Terrains != nullptr ? Terrains->FindGround(Terrain) : TSharedPtr<const FTerrainGround>();
}

MTerrainSculpts& FTerrainStrokes::GetSculpts(const MEditorContext& Editor)
{
    return Editor.GetApplication().GetSubsystem<MTerrainSculpts>();
}

TResult<void> FTerrainStrokes::MakeAsset(MEditorContext& Editor, MEntity Terrain)
{
    // Beside its height image, or in the Terrain folder
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Heights = Assets.FindAsset(Terrain.GetComponent<FTerrainComponent>().Heights);
    const FString Name = FString::Format("{} Sculpt", Terrain.GetName());
    const bool bBeside = Heights != nullptr && MAssetRegistry::CheckCanChange(*Heights).IsOk();
    const FString Folder = bBeside ? FPath::GetDirectory(Assets.GetDisplayPath(*Heights)) : FString("Content/Terrain");

    // The empty one that an undone or canceled first stroke left is used again
    for (const FAssetEntry& Entry : Assets.GetEntries(FTerrainAssetTypes::Sculpt))
    {
        const TSharedPtr<const FTerrainSculpt> Known =
            Assets.GetDisplayPath(Entry) == FPath::Combine(Folder, Name) ? GetSculpts(Editor).Find(Entry.Id)
                                                                         : TSharedPtr<const FTerrainSculpt>();
        if (Known.IsValid() && !Known->HasGrid())
        {
            Editor.GetTransactions().Modify(Terrain);
            Terrain.EditComponent<FTerrainComponent>().Sculpt = Entry.Id;
            return {};
        }
    }
    MCommandArguments Arguments;
    Arguments.SetArgument("name", Name);
    Arguments.SetArgument("type", FTerrainAssetTypes::Sculpt.GetText());
    Arguments.SetArgument("folder", Folder);
    const TOptional<FCommandResult> Made = Editor.RunCommand("asset.create", Arguments);
    if (!Made.IsSet())
    {
        return MakeError("No file can be made for the terrain's sculpt.");
    }
    Editor.GetTransactions().Modify(Terrain);
    Terrain.EditComponent<FTerrainComponent>().Sculpt = FAssetId(Made->Asset);
    return {};
}

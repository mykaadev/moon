#include "BlockoutPanel/Library/FBlockoutEdits.h"

#include "Blockout/Components/BlockoutComponents.h"
#include "Blockout/Library/FBlockoutSolids.h"
#include "BlockoutPanel/Library/FBlockoutDrafts.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "Components/Data/Components.h"
#include "Debug/DebugTypes.h"
#include "EditorContext/MEditorContext.h"
#include "Transactions/MTransactions.h"
#include "UI/Widgets/SUI.h"
#include "World/MWorld.h"

/** How near the mouse must be to a point and to a side to take it, in pixels */
static constexpr float PointReach = 12.0f;
static constexpr float EdgeReach = 9.0f;

/** The sides of the marks of points, in pixels */
static constexpr float PointMark = 7.0f;
static constexpr float SelectedMark = 11.0f;

/** The place on the line from A to B that is nearest to the sight line of Input */
static FVector FindNearest(const FToolViewInput& Input, const FVector& A, const FVector& B)
{
    const FVector Way = B - A;
    const FVector From = A - Input.RayStart;
    const FVector FlatWay = Way - Input.RayDirection * FVector::DotProduct(Way, Input.RayDirection);
    const FVector FlatFrom = From - Input.RayDirection * FVector::DotProduct(From, Input.RayDirection);
    const float Squared = FlatWay.LengthSquared();
    return A + Way * (Squared > 1.0e-6f ? FMath::Clamp(-FVector::DotProduct(FlatFrom, FlatWay) / Squared, 0.0f, 1.0f) : 0.0f);
}

bool FBlockoutEdits::HandleInput(FBlockoutPanelData& Data, MEditorContext& Editor, const FToolViewInput& Input, bool bPressed)
{
    if (Data.Drag.bOn)
    {
        SUI::HoldShortcut("Esc");
        const bool bCancel = SUI::IsShortcutPressed("Esc", true);
        if (bCancel || !Input.bHeld)
        {
            EndDrag(Data, Editor, bCancel);
            return true;
        }
        UpdateDrag(Data, Editor, Input);
        return true;
    }
    Data.SlicePoint.Reset();
    Data.Hover = Input.bOver ? FindParts(Data, Input) : FBlockoutParts();
    if (Data.Action == EBlockoutAction::Slice)
    {
        SUI::HoldShortcut("Esc");
        if (SUI::IsShortcutPressed("Esc", true))
        {
            Data.Action = EBlockoutAction::Select;
            return true;
        }
        FindSlice(Data, Input);
        if (bPressed && Input.bOver && Data.SlicePoint.IsSet())
        {
            const MEntity Entity = Data.Hover.Entity;
            Change(Editor, Entity, "Slice", [&Data](FBlockoutMeshComponent& Mesh)
            {
                FBlockoutSolids::Slice(Mesh.Solid, *Data.SlicePoint, Data.SliceNormal);
            });
            Editor.Select(Entity);
            Data.Selected = FBlockoutParts();
        }
        return true;
    }
    if (Data.Hover.IsEmpty())
    {
        // A click beside all parts lets go of them first; the next one selects as anywhere else
        if (bPressed && Input.bOver && !Data.Selected.IsEmpty())
        {
            Data.Selected = FBlockoutParts();
            return true;
        }
        return false;
    }
    if (bPressed && Input.bOver)
    {
        if (Input.bCtrl && Data.Selected.Entity == Data.Hover.Entity)
        {
            Toggle(Data.Selected, Data.Hover);
            return true;
        }

        // A press on a part that is selected takes all that are
        FBlockoutParts Both = Data.Selected;
        Toggle(Both, Data.Hover);
        const bool bSelected = Data.Selected.Entity == Data.Hover.Entity
            && Both.Faces.Num() + Both.Edges.Num() + Both.Points.Num()
                < Data.Selected.Faces.Num() + Data.Selected.Edges.Num() + Data.Selected.Points.Num();
        if (!bSelected)
        {
            Data.Selected = Data.Hover;
        }
        if (Editor.GetSelection() != Data.Hover.Entity)
        {
            Editor.Select(Data.Hover.Entity);
        }
        Data.Selected.Location = Data.Hover.Location;
        BeginDrag(Data, Input);
    }
    return true;
}

void FBlockoutEdits::UpdateSelection(FBlockoutPanelData& Data, const MEditorContext& Editor)
{
    Data.Main = FindSelected(Editor);
    const MEntity Entity = Data.Selected.Entity;
    if (!Entity.IsValid() || Entity != Data.Main)
    {
        Data.Selected = FBlockoutParts();
        return;
    }
    const FBlockoutSolid& Solid = Entity.GetComponent<FBlockoutMeshComponent>().Solid;
    const auto IsGone = [&Solid](int32 Point)
    {
        return !Solid.Points.IsValidIndex(Point);
    };
    const bool bGone = Data.Selected.Points.ContainsByPredicate(IsGone)
        || Data.Selected.Edges.ContainsByPredicate([Edges = Data.Selected.Edges.IsEmpty() ? TArray<FBlockoutEdge>()
                                                                                          : FBlockoutSolids::GatherEdges(Solid)](const FBlockoutEdge& Edge)
        {
            // Undo may leave both points without a side between them
            return !Edges.Contains(Edge);
        })
        || Data.Selected.Faces.ContainsByPredicate([&Solid](int32 Face)
        {
            return !Solid.Faces.IsValidIndex(Face);
        });
    if (bGone)
    {
        Data.Selected = FBlockoutParts();
    }
}

FBlockoutParts FBlockoutEdits::FindParts(const FBlockoutPanelData& Data, const FToolViewInput& Input)
{
    const EBlockoutPart Part = Data.Action == EBlockoutAction::Slice ? EBlockoutPart::Edge : Data.Part;
    const TOptional<FToolViewHit> Hit = Input.FindHit();
    const MEntity Under = Hit.IsSet() ? FindMesh(Hit->Entity) : MEntity();
    FBlockoutParts Best;
    if (Part == EBlockoutPart::Face)
    {
        const TOptional<FBlockoutHit> Face = Under.IsValid() ? FindFace(Under, Input) : TOptional<FBlockoutHit>();
        if (Face.IsSet())
        {
            Best.Entity = Under;
            Best.Faces = FBlockoutSolids::GatherFlat(Under.GetComponent<FBlockoutMeshComponent>().Solid, Face->Face);
            Best.Location = Under.ComputeWorldTransform().TransformPosition(Face->Location);
        }
        return Best;
    }

    // The mesh under the mouse, and the selected one, whose sides reach a little beyond it
    const bool bPoint = Part == EBlockoutPart::Point;
    float Nearest = bPoint ? PointReach : EdgeReach;
    float Distance = 0.0f;
    TArray<MEntity> Entities;
    for (const MEntity Entity : {Under, Data.Main, Data.Hover.Entity})
    {
        if (Entity.IsValid() && Entity.HasComponent<FBlockoutMeshComponent>() && !Entities.Contains(Entity))
        {
            Entities.Add(Entity);
        }
    }
    for (const MEntity Entity : Entities)
    {
        const FBlockoutSolid Solid =
            FBlockoutSolids::Transform(Entity.GetComponent<FBlockoutMeshComponent>().Solid, Entity.ComputeWorldTransform());
        const auto Compare = [&](const FVector& Location) -> bool
        {
            // What lies behind a surface cannot be meant; of two equally near the mouse, the one in front is
            const float Along = FVector::DotProduct(Location - Input.RayStart, Input.RayDirection);
            const float Pixels = Input.GetPixels(Location);
            const float Behind = Hit.IsSet() ? Along - FVector::DotProduct(Hit->Location - Input.RayStart, Input.RayDirection) : 0.0f;
            const float Slack = 2.0f * (bPoint ? PointReach : EdgeReach) * (Input.PixelSize + Input.PixelGrowth * Along) + 1.0f;
            const bool bNearer = Pixels < Nearest - 0.5f || (Pixels < Nearest + 0.5f && !Best.IsEmpty() && Along < Distance);
            if (Pixels > (bPoint ? PointReach : EdgeReach) || Behind > Slack || !bNearer)
            {
                return false;
            }
            Nearest = Pixels;
            Distance = Along;
            Best = FBlockoutParts();
            Best.Entity = Entity;
            Best.Location = Location;
            return true;
        };
        if (bPoint)
        {
            for (int32 Point = 0; Point < Solid.Points.Num(); ++Point)
            {
                if (Compare(Solid.Points[Point]))
                {
                    Best.Points.Add(Point);
                }
            }
            continue;
        }
        for (const FBlockoutEdge& Edge : FBlockoutSolids::GatherEdges(Solid))
        {
            if (Compare(FindNearest(Input, Solid.Points[Edge.First], Solid.Points[Edge.Second])))
            {
                Best.Edges.Add(Edge);
            }
        }
    }
    return Best;
}

void FBlockoutEdits::FindSlice(FBlockoutPanelData& Data, const FToolViewInput& Input)
{
    if (Data.Hover.Edges.IsEmpty())
    {
        return;
    }
    const MEntity Entity = Data.Hover.Entity;
    const FBlockoutSolid& Solid = Entity.GetComponent<FBlockoutMeshComponent>().Solid;
    const FVector Start = Solid.Points[Data.Hover.Edges[0].First];
    const FVector Way = Solid.Points[Data.Hover.Edges[0].Second] - Start;
    const float Length = Way.Length();
    const FVector Direction = Way.GetSafeNormal();
    const FVector Place = Entity.ComputeWorldTransform().InverseTransformPosition(Data.Hover.Location);
    const float Along = FBlockoutDrafts::Snap(
        FVector::DotProduct(Place - Start, Direction), Input.bCtrl ? 0.0f : Data.Settings.Grid);
    if (Along > 0.1f && Along < Length - 0.1f)
    {
        Data.SlicePoint = Start + Direction * Along;
        Data.SliceNormal = Direction;
    }
}

/** True when a face of Before looks the other way or covers nothing in After, such as the top of a box under its bottom */
static bool TurnsFaces(const FBlockoutSolid& Before, const FBlockoutSolid& After)
{
    for (int32 Face = 0; Face < Before.Faces.Num(); ++Face)
    {
        if (FVector::DotProduct(FBlockoutSolids::GetNormal(Before, Face), FBlockoutSolids::GetNormal(After, Face)) <= 0.0f)
        {
            return true;
        }
    }
    return false;
}

void FBlockoutEdits::BeginDrag(FBlockoutPanelData& Data, const FToolViewInput& Input)
{
    const FBlockoutSolid& Solid = Data.Selected.Entity.GetComponent<FBlockoutMeshComponent>().Solid;
    Data.Drag = FBlockoutDrag();
    Data.Drag.bOn = true;
    Data.Drag.Before = Solid;
    Data.Drag.Start = Data.Selected.Location;
    Data.Drag.bExtrude = Input.bShift && !Data.Selected.Faces.IsEmpty();
    if (!Data.Selected.Faces.IsEmpty())
    {
        Data.Drag.Axis =
            Data.Selected.Entity.ComputeWorldTransform().Rotation.RotateVector(FBlockoutSolids::GetNormal(Solid, Data.Hover.Faces[0]));
        Data.Drag.PullAxis = FBlockoutDrafts::GetPullAxis(Input, Data.Drag.Axis);
    }
}

void FBlockoutEdits::UpdateDrag(FBlockoutPanelData& Data, MEditorContext& Editor, const FToolViewInput& Input)
{
    FBlockoutDrag& Drag = Data.Drag;
    const MEntity Entity = Data.Selected.Entity;
    if (!Entity.IsValid() || !Entity.HasComponent<FBlockoutMeshComponent>())
    {
        EndDrag(Data, Editor, false);
        return;
    }
    const FTransform Space = Entity.ComputeWorldTransform();
    const float Grid = Input.bCtrl ? 0.0f : Data.Settings.Grid;
    const TArray<int32> Points = GetPoints(Drag.Before, Data.Selected);
    FVector Offset;
    if (!Data.Selected.Faces.IsEmpty())
    {
        const TOptional<float> Along = FBlockoutDrafts::FindAlong(Input, Drag.Start, Drag.PullAxis);
        if (!Along.IsSet())
        {
            return;
        }

        // A face that looks along an axis of the world goes to the grid itself; a slanted one moves in steps of it
        const bool bStraight = FMath::Abs(Drag.Axis.X) > 0.9999f || FMath::Abs(Drag.Axis.Y) > 0.9999f || FMath::Abs(Drag.Axis.Z) > 0.9999f;
        const float From = bStraight ? FVector::DotProduct(Space.TransformPosition(Drag.Before.Points[Points[0]]), Drag.Axis) : 0.0f;
        Offset = Drag.Axis * (FBlockoutDrafts::Snap(From + *Along, Grid) - From);
        if (FMath::Abs(*Along) < Grid * 0.5f)
        {
            Offset = FVector();
        }
    }
    else
    {
        // Over the ground, or with Shift up and down
        const FVector Way = Input.bShift ? FVector::Up() : FVector();
        const FVector Grabbed = Space.TransformPosition(Drag.Before.Points[Points[0]]);
        FVector Target = Grabbed;
        if (Input.bShift)
        {
            const TOptional<float> Along = FBlockoutDrafts::FindAlong(Input, Drag.Start, Way);
            if (!Along.IsSet())
            {
                return;
            }
            Target.Z = FBlockoutDrafts::Snap(Grabbed.Z + *Along, Grid);
        }
        else
        {
            FBlockoutGround Ground;
            Ground.Origin = Drag.Start;
            const TOptional<FVector2> Moved = FBlockoutDrafts::FindPlace(Ground, Input, 0.0f);
            if (!Moved.IsSet())
            {
                return;
            }
            Target.X = FBlockoutDrafts::Snap(Grabbed.X + Moved->X, Grid);
            Target.Y = FBlockoutDrafts::Snap(Grabbed.Y + Moved->Y, Grid);
            if (Moved->Length() < Grid * 0.5f)
            {
                Target = Grabbed;
            }
        }
        Offset = Target - Grabbed;
    }
    if ((Offset - Drag.Offset).Length() < 0.001f)
    {
        return;
    }
    const FVector Local = Space.InverseTransformPosition(Space.Location + Offset);
    FBlockoutSolid Solid = Drag.Before;
    if (Drag.bExtrude)
    {
        FBlockoutSolids::ExtrudeFaces(Solid, Data.Selected.Faces, Local);
    }
    else
    {
        FBlockoutSolids::MovePoints(Solid, Points, Local);
        if (TurnsFaces(Drag.Before, Solid))
        {
            return;
        }
    }
    if (!Drag.bMoved)
    {
        Drag.bMoved = true;
        Editor.GetTransactions().Begin(Drag.bExtrude  ? "Extrude Faces"
                : !Data.Selected.Faces.IsEmpty() ? "Pull Faces"
                : !Data.Selected.Edges.IsEmpty() ? "Move Edges"
                                                 : "Move Points",
            EChangeSource::Editor);
        Editor.GetTransactions().Modify(Entity);
    }
    Drag.Offset = Offset;
    Entity.EditComponent<FBlockoutMeshComponent>().Solid = MoveTemp(Solid);
}

void FBlockoutEdits::EndDrag(FBlockoutPanelData& Data, MEditorContext& Editor, bool bCancel)
{
    const bool bMoved = Data.Drag.bMoved;
    const bool bBack = bCancel || Data.Drag.Offset.Length() < 0.001f;
    Data.Drag = FBlockoutDrag();
    if (!bMoved || !Editor.GetTransactions().IsOpen())
    {
        return;
    }
    if (bBack)
    {
        (void)Editor.GetTransactions().Cancel();
        return;
    }
    Editor.GetTransactions().End();
}

TArray<int32> FBlockoutEdits::GetPoints(const FBlockoutSolid& Solid, const FBlockoutParts& Parts)
{
    TArray<int32> Points = Parts.Points;
    for (const FBlockoutEdge& Edge : Parts.Edges)
    {
        for (const int32 Point : {Edge.First, Edge.Second})
        {
            if (!Points.Contains(Point))
            {
                Points.Add(Point);
            }
        }
    }
    return Parts.Faces.IsEmpty() ? Points : FBlockoutSolids::GatherPoints(Solid, Parts.Faces);
}

/** Adds each of Parts to Selected, or takes them out when all are in it */
template <typename PartType>
static void ToggleParts(TArray<PartType>& Selected, const TArray<PartType>& Parts)
{
    const bool bAll = !Parts.ContainsByPredicate([&Selected](const PartType& Part)
    {
        return !Selected.Contains(Part);
    });
    for (const PartType& Part : Parts)
    {
        const int32 Index = Selected.Find(Part);
        if (bAll)
        {
            Selected.RemoveAt(Index);
        }
        else if (Index == IndexNone)
        {
            Selected.Add(Part);
        }
    }
}

void FBlockoutEdits::Toggle(FBlockoutParts& Selected, const FBlockoutParts& Parts)
{
    ToggleParts(Selected.Faces, Parts.Faces);
    ToggleParts(Selected.Edges, Parts.Edges);
    ToggleParts(Selected.Points, Parts.Points);
}

void FBlockoutEdits::Finish(const FBlockoutPanelData& Data, MEditorContext& Editor)
{
    const bool bOutline = Data.Action == EBlockoutAction::Outline;
    const FString Name = bOutline || !Data.Form.IsSet() ? FString("Outline") : Data.Form.GetStruct()->DisplayName;
    FVector Middle;
    const FBlockoutSolid Solid = FBlockoutDrafts::MakeSolid(Data, Middle);
    const FTransform Place(Middle, Data.Draft.Ground.Rotation, FVector::One());
    const FAssetId Material = Data.Settings.Material;
    const MEntity On = Data.Draft.Ground.Entity.IsValid() ? Data.Draft.Ground.Entity : FindSelected(Editor);
    if (Data.Result == EBlockoutResult::New || (Data.Result == EBlockoutResult::Join && !On.IsValid()))
    {
        if (const TResult<MEntity> Made = Add(Editor, Name, Solid, Place, Material); Made.IsError())
        {
            SUI::Notify(EUINotify::Error, Made.GetError().Message);
        }
        return;
    }
    const FBlockoutSolid InWorld = FBlockoutSolids::Transform(Solid, Place);
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(FString::Format("{} {}", Data.Result == EBlockoutResult::Join ? "Join" : "Cut", Name), EChangeSource::Editor);
    bool bChanged = false;
    if (Data.Result == EBlockoutResult::Join)
    {
        bChanged = Combine(Editor, On, InWorld, Material, EBlockoutCombine::Join);
    }
    else
    {
        for (const MEntity Entity : GatherTouched(Editor, InWorld))
        {
            bChanged = Combine(Editor, Entity, InWorld, Material, EBlockoutCombine::Cut) || bChanged;
        }
    }
    if (!bChanged)
    {
        (void)Transactions.Cancel();
        SUI::Notify(EUINotify::Info, "The shape reaches into no blockout mesh. Push it into one to cut.");
        return;
    }
    Transactions.End();
}

TResult<MEntity> FBlockoutEdits::Add(
    MEditorContext& Editor, FStringView Name, const FBlockoutSolid& Solid, const FTransform& Place, FAssetId Material)
{
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(FString::Format("Add {}", Name), EChangeSource::Editor);
    MCommandArguments Arguments;
    Arguments.SetArgument("name", Name);
    const TOptional<FCommandResult> Made = Editor.RunCommand("entity.create", Arguments);
    const MEntity Entity = Made.IsSet() ? FWorldCommands::GetResultEntity(Editor.GetShownWorld(), *Made) : MEntity();
    if (!Entity.IsValid())
    {
        (void)Transactions.Cancel();
        return MakeError("No entity can be made for the {}.", Name);
    }
    FTransform& Local = Entity.EditComponent<FTransformComponent>().Local;
    Local = Place;

    // Adding 0 makes a plain 0 of -0, which would show in the Details
    Local.Location = Local.Location + FVector();
    FBlockoutMeshComponent Mesh;
    Mesh.Solid = Solid;
    Mesh.Material = Material;
    Entity.AddComponent(Mesh);
    Editor.GetShownWorld().RefreshTransforms();
    Transactions.End();
    Editor.Select(Entity);
    return Entity;
}

bool FBlockoutEdits::Combine(
    MEditorContext& Editor, MEntity Entity, const FBlockoutSolid& Solid, FAssetId Material, EBlockoutCombine How)
{
    const FBlockoutMeshComponent& Mesh = Entity.GetComponent<FBlockoutMeshComponent>();
    FBlockoutSolid Other = FBlockoutSolids::InverseTransform(Solid, Entity.ComputeWorldTransform());
    for (FBlockoutFace& Face : Other.Faces)
    {
        const FAssetId Own = Face.Material.IsValid() ? Face.Material : Material;
        Face.Material = Own == Mesh.Material ? FAssetId() : Own;
    }
    FBlockoutSolid Combined = FBlockoutSolids::Combine(Mesh.Solid, Other, How);
    if (How == EBlockoutCombine::Cut && Combined.Points.Num() == Mesh.Solid.Points.Num() && Combined.Faces.Num() == Mesh.Solid.Faces.Num())
    {
        // Boxes that only touch count as reached, but lose nothing
        FVector Min;
        FVector Max;
        FVector OldMin;
        FVector OldMax;
        FBlockoutSolids::GetBounds(Combined, Min, Max);
        FBlockoutSolids::GetBounds(Mesh.Solid, OldMin, OldMax);
        if ((Min - OldMin).Length() + (Max - OldMax).Length() < 0.1f)
        {
            return false;
        }
    }
    if (Combined.Faces.IsEmpty())
    {
        MCommandArguments Arguments;
        Arguments.SetArgument("entity", FWorldCommands::GetReference(Entity));
        return Editor.RunCommand("entity.delete", Arguments).IsSet();
    }
    Editor.GetTransactions().Modify(Entity);
    Entity.EditComponent<FBlockoutMeshComponent>().Solid = MoveTemp(Combined);
    return true;
}

TArray<MEntity> FBlockoutEdits::GatherTouched(MEditorContext& Editor, const FBlockoutSolid& Solid)
{
    FVector Min;
    FVector Max;
    FBlockoutSolids::GetBounds(Solid, Min, Max);
    TArray<MEntity> Entities;
    Editor.GetShownWorld().Each<FBlockoutMeshComponent>([&](MEntity Entity, const FBlockoutMeshComponent& Mesh)
    {
        FVector Low;
        FVector High;
        FBlockoutSolids::GetBounds(FBlockoutSolids::Transform(Mesh.Solid, Entity.ComputeWorldTransform()), Low, High);
        const bool bApart = Low.X >= Max.X || Low.Y >= Max.Y || Low.Z >= Max.Z || High.X <= Min.X || High.Y <= Min.Y || High.Z <= Min.Z;
        if (Entity.IsActive() && !bApart)
        {
            Entities.Add(Entity);
        }
    });
    return Entities;
}

void FBlockoutEdits::Change(
    MEditorContext& Editor, MEntity Entity, FStringView Title, const TFunction<void(FBlockoutMeshComponent&)>& Change)
{
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(Title, EChangeSource::Editor);
    Transactions.Modify(Entity);
    Change(Entity.EditComponent<FBlockoutMeshComponent>());
    Transactions.End();
}

MEntity FBlockoutEdits::FindMesh(MEntity Entity)
{
    for (MEntity Each = Entity; Each.IsValid(); Each = Each.GetParent())
    {
        if (Each.HasComponent<FBlockoutMeshComponent>())
        {
            return Each;
        }
        if (!Each.HasComponent<FGeneratedComponent>())
        {
            // Another mesh that hangs from a blockout mesh is no part of it
            break;
        }
    }
    return MEntity();
}

MEntity FBlockoutEdits::FindSelected(const MEditorContext& Editor)
{
    const MEntity Entity = Editor.GetSelection();
    return Entity.IsValid() && Entity.HasComponent<FBlockoutMeshComponent>() ? Entity : MEntity();
}

TOptional<FBlockoutHit> FBlockoutEdits::FindFace(MEntity Entity, const FToolViewInput& Input)
{
    const FTransform Space = Entity.ComputeWorldTransform();
    const FVector Start = Space.InverseTransformPosition(Input.RayStart);
    const FVector Direction = Space.InverseTransformPosition(Input.RayStart + Input.RayDirection) - Start;
    return FBlockoutSolids::Raycast(Entity.GetComponent<FBlockoutMeshComponent>().Solid, Start, Direction);
}

void FBlockoutEdits::AddShapes(const FBlockoutPanelData& Data, FColor Color, FColor CutColor, TArray<FDebugShape>& Out)
{
    const auto AddLine = [&Out](const FVector& From, const FVector& To, float Thickness, FColor LineColor)
    {
        FDebugShape& Line = Out.Emplace();
        Line.Type = EDebugShape::Line3D;
        Line.From = From;
        Line.To = To;
        Line.Thickness = Thickness;
        Line.bOnTop = true;
        Line.Color = LineColor;
    };
    const auto AddPoint = [&Out](const FVector& Location, float Side, FColor PointColor)
    {
        FDebugShape& Point = Out.Emplace();
        Point.Type = EDebugShape::Point3D;
        Point.From = Location;
        Point.Thickness = Side;
        Point.bOnTop = true;
        Point.Color = PointColor;
    };
    const auto AddParts = [&](const FBlockoutParts& Parts, float Thickness, FColor PartColor)
    {
        if (!Parts.Entity.IsValid() || !Parts.Entity.HasComponent<FBlockoutMeshComponent>())
        {
            return;
        }
        const FBlockoutSolid& Solid = Parts.Entity.GetComponent<FBlockoutMeshComponent>().Solid;
        const FTransform Space = Parts.Entity.ComputeWorldTransform();

        // Around several flat faces, only the sides that do not lie between two of them
        TArray<FBlockoutEdge> Outline;
        for (const int32 Face : Parts.Faces)
        {
            const int32 Count = Solid.Faces.IsValidIndex(Face) ? Solid.Faces[Face].Corners.Num() : 0;
            for (int32 Corner = 0; Corner < Count; ++Corner)
            {
                const FBlockoutEdge Edge(Solid.Faces[Face].Corners[Corner], Solid.Faces[Face].Corners[(Corner + 1) % Count]);
                const int32 Had = Outline.Find(Edge);
                if (Had != IndexNone)
                {
                    Outline.RemoveAt(Had);
                }
                else
                {
                    Outline.Add(Edge);
                }
            }
        }
        Outline.Append(Parts.Edges);
        for (const FBlockoutEdge& Edge : Outline)
        {
            if (Solid.Points.IsValidIndex(Edge.First) && Solid.Points.IsValidIndex(Edge.Second))
            {
                AddLine(Space.TransformPosition(Solid.Points[Edge.First]), Space.TransformPosition(Solid.Points[Edge.Second]), Thickness, PartColor);
            }
        }
        for (const int32 Point : Parts.Points)
        {
            if (Solid.Points.IsValidIndex(Point))
            {
                AddPoint(Space.TransformPosition(Solid.Points[Point]), SelectedMark, PartColor);
            }
        }
    };
    const bool bDraws = Data.Action == EBlockoutAction::Shape || Data.Action == EBlockoutAction::Outline;
    const FColor DraftColor = Data.Result == EBlockoutResult::Cut ? CutColor : Color;
    if (bDraws)
    {
        const FBlockoutDraft& Draft = Data.Draft;
        if (Data.Next.IsSet())
        {
            AddPoint(*Data.Next, SelectedMark, FColor::White());
        }
        if (Draft.Stage == EBlockoutStage::None)
        {
            return;
        }
        if (Draft.Stage == EBlockoutStage::Height && FMath::Abs(Draft.Height) > 0.0f)
        {
            FVector Middle;
            const FBlockoutSolid Solid = FBlockoutDrafts::MakeSolid(Data, Middle);
            const FTransform Place(Middle, Draft.Ground.Rotation, FVector::One());
            for (const FBlockoutEdge& Edge : FBlockoutSolids::GatherEdges(Solid))
            {
                AddLine(Place.TransformPosition(Solid.Points[Edge.First]), Place.TransformPosition(Solid.Points[Edge.Second]), 2.0f, DraftColor);
            }
            return;
        }
        TArray<FVector2> Corners = Draft.Corners;
        if (Data.Action == EBlockoutAction::Shape && Corners.Num() == 2)
        {
            Corners = {Corners[0], FVector2(Corners[1].X, Corners[0].Y), Corners[1], FVector2(Corners[0].X, Corners[1].Y)};
        }
        const bool bOpen = Data.Action == EBlockoutAction::Outline && Draft.Stage == EBlockoutStage::Ground;
        for (int32 Index = 0; Index < Corners.Num(); ++Index)
        {
            const FVector From = FBlockoutDrafts::ToWorld(Draft.Ground, Corners[Index]);
            if (Index + 1 < Corners.Num() || !bOpen)
            {
                AddLine(From, FBlockoutDrafts::ToWorld(Draft.Ground, Corners[(Index + 1) % Corners.Num()]), 2.0f, DraftColor);
            }
            else if (Data.Next.IsSet())
            {
                AddLine(From, *Data.Next, 1.0f, FColor::White());
            }
            if (bOpen)
            {
                AddPoint(From, PointMark, DraftColor);
            }
        }
        return;
    }
    const bool bParts = Data.Part != EBlockoutPart::Object || Data.Action == EBlockoutAction::Slice;
    const MEntity Shown = Data.Hover.Entity.IsValid() ? Data.Hover.Entity : Data.Main;
    if (!bParts || !Shown.IsValid() || !Shown.HasComponent<FBlockoutMeshComponent>())
    {
        return;
    }
    const FBlockoutSolid& Solid = Shown.GetComponent<FBlockoutMeshComponent>().Solid;
    const FTransform Space = Shown.ComputeWorldTransform();
    for (const FBlockoutEdge& Edge : FBlockoutSolids::GatherEdges(Solid))
    {
        AddLine(Space.TransformPosition(Solid.Points[Edge.First]), Space.TransformPosition(Solid.Points[Edge.Second]), 1.0f, Color.WithAlpha(120));
    }
    if (Data.Part == EBlockoutPart::Point && Data.Action == EBlockoutAction::Select)
    {
        for (const FVector& Point : Solid.Points)
        {
            AddPoint(Space.TransformPosition(Point), PointMark, Color);
        }
    }
    if (Data.Action == EBlockoutAction::Slice)
    {
        if (Data.SlicePoint.IsSet())
        {
            const TArray<FVector> Lines = FBlockoutSolids::GetSection(Solid, *Data.SlicePoint, Data.SliceNormal);
            for (int32 Index = 0; Index + 1 < Lines.Num(); Index += 2)
            {
                AddLine(Space.TransformPosition(Lines[Index]), Space.TransformPosition(Lines[Index + 1]), 2.0f, FColor::White());
            }
            AddPoint(Space.TransformPosition(*Data.SlicePoint), SelectedMark, FColor::White());
        }
        return;
    }
    if (!Data.Drag.bOn)
    {
        AddParts(Data.Hover, 2.0f, Color);
    }
    AddParts(Data.Selected, 3.0f, FColor::White());
}

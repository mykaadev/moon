#include "BlockoutEditor/BlockoutPanel/Libraries/LBlockoutEditsLibrary.h"

#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Blockout/Components/CBlockoutMeshComponent.h"
#include "Blockout/Libraries/LBlockoutSolidsLibrary.h"
#include "BlockoutEditor/BlockoutPanel/Libraries/LBlockoutDraftsLibrary.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Types/DebugTypes.h"
#include "World/Objects/MWorld.h"

/** How near the mouse must be to a point and to a side to take it, in pixels */
static constexpr float PointReach = 12.0f;
static constexpr float EdgeReach = 9.0f;

/** The sides of the marks of points, in pixels */
static constexpr float PointMark = 7.0f;
static constexpr float SelectedMark = 11.0f;

/** From which cosine of the angle between them two faces face one way */
static constexpr float SameWay = 0.9999f;

/** The place on the line from A to B that is nearest to the sight line of Input */
static FVector FindNearest(const FToolViewInput& Input, const FVector& A, const FVector& B)
{
    const FVector Way = B - A;
    const FVector From = A - Input.RayStart;
    const FVector FlatWay = Way - Input.RayDirection * FVector::DotProduct(Way, Input.RayDirection);
    const FVector FlatFrom = From - Input.RayDirection * FVector::DotProduct(From, Input.RayDirection);
    const float Squared = FlatWay.LengthSquared();
    return A + Way * (Squared > 1.0e-6f ? LMathLibrary::Clamp(-FVector::DotProduct(FlatFrom, FlatWay) / Squared, 0.0f, 1.0f) : 0.0f);
}

bool LBlockoutEditsLibrary::HandleInput(FBlockoutPanelData& Data, IEditorContext& Editor, const FToolViewInput& Input)
{
    if (Data.Drag.bOn)
    {
        LUILibrary::HoldShortcut("Esc");
        const bool bCancel = LUILibrary::IsShortcutPressed("Esc", true);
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
        LUILibrary::HoldShortcut("Esc");
        if (LUILibrary::IsShortcutPressed("Esc", true))
        {
            Data.Action = EBlockoutAction::Select;
            return true;
        }
        FindSlice(Data, Input);
        if (Input.bPressed && Input.bOver && Data.SlicePoint.IsSet())
        {
            const FEntity Entity = Data.Hover.Entity;
            Change(Editor, Entity, "Slice", [&Data](CBlockoutMeshComponent& Mesh)
            {
                LBlockoutSolidsLibrary::Slice(Mesh.Solid, *Data.SlicePoint, Data.SliceNormal);
            });
            Editor.Select(Entity);
            Data.Selected = FBlockoutParts();
        }
        return true;
    }
    if (Data.Hover.IsEmpty())
    {
        // A click beside all parts lets go of them first; the next one selects as anywhere else
        if (Input.bPressed && Input.bOver && !Data.Selected.IsEmpty())
        {
            Data.Selected = FBlockoutParts();
            return true;
        }
        return false;
    }
    if (Input.bPressed && Input.bOver)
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

void LBlockoutEditsLibrary::UpdateSelection(FBlockoutPanelData& Data, const IEditorContext& Editor)
{
    Data.Main = FindSelected(Editor);
    const FEntity Entity = Data.Selected.Entity;
    if (!Entity.IsValid() || Entity != Data.Main)
    {
        Data.Selected = FBlockoutParts();
        return;
    }
    const FBlockoutSolid& Solid = Entity.GetComponent<CBlockoutMeshComponent>().Solid;
    const auto IsGone = [&Solid](int32 Point)
    {
        return !Solid.Points.IsValidIndex(Point);
    };
    const bool bGone = Data.Selected.Points.ContainsByPredicate(IsGone)
        || Data.Selected.Edges.ContainsByPredicate([&Solid](const FBlockoutEdge& Edge)
        {
            // Undo may leave both points without a side between them
            return !LBlockoutSolidsLibrary::HasEdge(Solid, Edge);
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

FBlockoutParts LBlockoutEditsLibrary::FindParts(const FBlockoutPanelData& Data, const FToolViewInput& Input)
{
    const EBlockoutPart Part = Data.Action == EBlockoutAction::Slice ? EBlockoutPart::Edge : Data.Part;
    const TOptional<FToolViewHit> Hit = Input.FindHit();
    const FEntity Under = Hit.IsSet() ? FindMesh(Hit->Entity) : FEntity();
    FBlockoutParts Best;
    if (Part == EBlockoutPart::Face)
    {
        const TOptional<FBlockoutHit> Face = Under.IsValid() ? FindFace(Under, Input) : TOptional<FBlockoutHit>();
        if (Face.IsSet())
        {
            Best.Entity = Under;
            Best.Faces = LBlockoutSolidsLibrary::GatherFlat(Under.GetComponent<CBlockoutMeshComponent>().Solid, Face->Face);
            Best.Location = Under.ComputeWorldTransform().TransformPosition(Face->Location);
        }
        return Best;
    }

    // The mesh under the mouse, and the selected one, whose sides reach a little beyond it
    const bool bPoint = Part == EBlockoutPart::Point;
    float Nearest = bPoint ? PointReach : EdgeReach;
    float Distance = 0.0f;
    TArray<FEntity> Entities;
    for (const FEntity Entity : {Under, Data.Main, Data.Hover.Entity})
    {
        if (Entity.IsValid() && Entity.HasComponent<CBlockoutMeshComponent>() && !Entities.Contains(Entity))
        {
            Entities.Add(Entity);
        }
    }
    for (const FEntity Entity : Entities)
    {
        const FBlockoutSolid Solid =
            LBlockoutSolidsLibrary::Transform(Entity.GetComponent<CBlockoutMeshComponent>().Solid, Entity.ComputeWorldTransform());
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
        for (const FBlockoutEdge& Edge : LBlockoutSolidsLibrary::GatherEdges(Solid))
        {
            if (Compare(FindNearest(Input, Solid.Points[Edge.First], Solid.Points[Edge.Second])))
            {
                Best.Edges.Add(Edge);
            }
        }
    }
    return Best;
}

void LBlockoutEditsLibrary::FindSlice(FBlockoutPanelData& Data, const FToolViewInput& Input)
{
    if (Data.Hover.Edges.IsEmpty())
    {
        return;
    }
    const FEntity Entity = Data.Hover.Entity;
    const FBlockoutSolid& Solid = Entity.GetComponent<CBlockoutMeshComponent>().Solid;
    const FVector Start = Solid.Points[Data.Hover.Edges[0].First];
    const FVector Way = Solid.Points[Data.Hover.Edges[0].Second] - Start;
    const float Length = Way.Length();
    const FVector Direction = Way.GetSafeNormal();
    const FVector Place = Entity.ComputeWorldTransform().InverseTransformPosition(Data.Hover.Location);
    const float Along = LBlockoutDraftsLibrary::Snap(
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
        if (FVector::DotProduct(LBlockoutSolidsLibrary::GetNormal(Before, Face), LBlockoutSolidsLibrary::GetNormal(After, Face)) <= 0.0f)
        {
            return true;
        }
    }
    return false;
}

void LBlockoutEditsLibrary::BeginDrag(FBlockoutPanelData& Data, const FToolViewInput& Input)
{
    const FBlockoutSolid& Solid = Data.Selected.Entity.GetComponent<CBlockoutMeshComponent>().Solid;
    Data.Drag = FBlockoutDrag();
    Data.Drag.bOn = true;
    Data.Drag.Before = Solid;
    Data.Drag.Start = Data.Selected.Location;
    Data.Drag.bExtrude = Input.bShift && !Data.Selected.Faces.IsEmpty();
    if (!Data.Selected.Faces.IsEmpty())
    {
        Data.Drag.Axis = LBlockoutSolidsLibrary::GetWorldNormal(Solid, Data.Hover.Faces[0], Data.Selected.Entity.ComputeWorldTransform());
        Data.Drag.PullAxis = LBlockoutDraftsLibrary::GetPullAxis(Input, Data.Drag.Axis);
    }
}

void LBlockoutEditsLibrary::UpdateDrag(FBlockoutPanelData& Data, IEditorContext& Editor, const FToolViewInput& Input)
{
    FBlockoutDrag& Drag = Data.Drag;
    const FEntity Entity = Data.Selected.Entity;
    if (!Entity.IsValid() || !Entity.HasComponent<CBlockoutMeshComponent>())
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
        const TOptional<float> Along = LBlockoutDraftsLibrary::FindAlong(Input, Drag.Start, Drag.PullAxis);
        if (!Along.IsSet())
        {
            return;
        }

        // A face that looks along an axis of the world goes to the grid itself; a slanted one moves in steps of it
        const bool bStraight = LMathLibrary::Abs(Drag.Axis.X) > 0.9999f || LMathLibrary::Abs(Drag.Axis.Y) > 0.9999f || LMathLibrary::Abs(Drag.Axis.Z) > 0.9999f;
        const float From = bStraight ? FVector::DotProduct(Space.TransformPosition(Drag.Before.Points[Points[0]]), Drag.Axis) : 0.0f;
        Offset = Drag.Axis * (LBlockoutDraftsLibrary::Snap(From + *Along, Grid) - From);
        if (LMathLibrary::Abs(*Along) < Grid * 0.5f)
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
            const TOptional<float> Along = LBlockoutDraftsLibrary::FindAlong(Input, Drag.Start, Way);
            if (!Along.IsSet())
            {
                return;
            }
            Target.Z = LBlockoutDraftsLibrary::Snap(Grabbed.Z + *Along, Grid);
        }
        else
        {
            FBlockoutGround Ground;
            Ground.Origin = Drag.Start;
            const TOptional<FVector2> Moved = LBlockoutDraftsLibrary::FindPlace(Ground, Input, 0.0f);
            if (!Moved.IsSet())
            {
                return;
            }
            Target.X = LBlockoutDraftsLibrary::Snap(Grabbed.X + Moved->X, Grid);
            Target.Y = LBlockoutDraftsLibrary::Snap(Grabbed.Y + Moved->Y, Grid);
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
        LBlockoutSolidsLibrary::ExtrudeFaces(Solid, Data.Selected.Faces, Local);
    }
    else
    {
        LBlockoutSolidsLibrary::MovePoints(Solid, Points, Local);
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
    Entity.EditComponent<CBlockoutMeshComponent>().Solid = MoveTemp(Solid);
}

void LBlockoutEditsLibrary::EndDrag(FBlockoutPanelData& Data, IEditorContext& Editor, bool bCancel)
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

TArray<int32> LBlockoutEditsLibrary::GetPoints(const FBlockoutSolid& Solid, const FBlockoutParts& Parts)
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
    return Parts.Faces.IsEmpty() ? Points : LBlockoutSolidsLibrary::GatherPoints(Solid, Parts.Faces);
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

void LBlockoutEditsLibrary::Toggle(FBlockoutParts& Selected, const FBlockoutParts& Parts)
{
    ToggleParts(Selected.Faces, Parts.Faces);
    ToggleParts(Selected.Edges, Parts.Edges);
    ToggleParts(Selected.Points, Parts.Points);
}

void LBlockoutEditsLibrary::Finish(const FBlockoutPanelData& Data, IEditorContext& Editor)
{
    const bool bOutline = Data.Action == EBlockoutAction::Outline;
    const FString Name = bOutline || !Data.Form.IsSet() ? FString("Outline") : Data.Form.GetStruct()->DisplayName;
    FVector Middle;
    const FBlockoutSolid Solid = LBlockoutDraftsLibrary::MakeSolid(Data, Middle);
    const FTransform Place(Middle, Data.Draft.Ground.Rotation, FVector::One());
    const FAssetId Material = Data.Settings.Material;
    const FEntity On = Data.Draft.Ground.Entity.IsValid() ? Data.Draft.Ground.Entity : FindSelected(Editor);
    if (Data.Result == EBlockoutResult::New || (Data.Result == EBlockoutResult::Join && !On.IsValid()))
    {
        if (const TResult<FEntity> Made = Add(Editor, Name, Solid, Place, Material); Made.IsError())
        {
            LUILibrary::Notify(EUINotify::Error, Made.GetError().Message);
        }
        return;
    }
    const FBlockoutSolid InWorld = LBlockoutSolidsLibrary::Transform(Solid, Place);
    const bool bJoin = Data.Result == EBlockoutResult::Join;
    const TResult<bool> Changed = Combine(Editor, bJoin ? TArray<FEntity>({On}) : GatherTouched(Editor, InWorld), Name, InWorld,
        Material, bJoin ? EBlockoutCombine::Join : EBlockoutCombine::Cut);
    if (Changed.IsError())
    {
        LUILibrary::Notify(EUINotify::Error, Changed.GetError().Message);
    }
    else if (!*Changed)
    {
        LUILibrary::Notify(EUINotify::Info, "The shape reaches into no blockout mesh. Push it into one to cut.");
    }
}

TResult<FEntity> LBlockoutEditsLibrary::Add(
    IEditorContext& Editor, FStringView Name, const FBlockoutSolid& Solid, const FTransform& Place, FAssetId Material)
{
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(FString::Format("Add {}", Name), EChangeSource::Editor);
    FCommandArguments Arguments;
    Arguments.SetArgument("name", Name);
    const TOptional<FCommandResult> Made = Editor.RunCommand("entity.create", Arguments);
    const FEntity Entity = Made.IsSet() ? LWorldCommandsLibrary::GetResultEntity(Editor.GetShownWorld(), *Made) : FEntity();
    if (!Entity.IsValid())
    {
        (void)Transactions.Cancel();
        return MakeError("No entity can be made for the {}.", Name);
    }
    FTransform& Local = Entity.EditComponent<CTransformComponent>().Local;
    Local = Place;

    // Adding 0 makes a plain 0 of -0, which would show in the Details
    Local.Location = Local.Location + FVector();
    CBlockoutMeshComponent Mesh;
    Mesh.Solid = Solid;
    Mesh.Material = Material;
    Entity.AddComponent(Mesh);
    Editor.GetShownWorld().RefreshTransforms();
    Transactions.End();
    Editor.Select(Entity);
    return Entity;
}

TResult<bool> LBlockoutEditsLibrary::Combine(IEditorContext& Editor, const TArray<FEntity>& Entities, FStringView Name,
    const FBlockoutSolid& Solid, FAssetId Material, EBlockoutCombine How)
{
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(FString::Format("{} {}", How == EBlockoutCombine::Join ? "Join" : "Cut", Name), EChangeSource::Editor);
    bool bChanged = false;
    TArray<FEntity> Empty;
    for (const FEntity Entity : Entities)
    {
        TOptional<FBlockoutSolid> Worked =
            Work(Entity.GetComponent<CBlockoutMeshComponent>(), Entity.ComputeWorldTransform(), Solid, Material, How);
        if (!Worked.IsSet())
        {
            continue;
        }
        bChanged = true;
        if (Worked->Faces.IsEmpty())
        {
            // Not yet, since that would take the children, which may still be among the entities to work on
            Empty.Add(Entity);
            continue;
        }
        Transactions.Modify(Entity);
        Entity.EditComponent<CBlockoutMeshComponent>().Solid = MoveTemp(*Worked);
    }
    ENGINE_RETURN_IF_ERROR(DeleteAndEnd(Editor, Empty));
    return bChanged;
}

TResult<void> LBlockoutEditsLibrary::CombineMeshes(IEditorContext& Editor, FEntity Main, const TArray<FEntity>& Others, EBlockoutCombine How)
{
    // Main and the others may be parents of each other, so nothing goes before all of them are worked in
    const FTransform Space = Main.ComputeWorldTransform();
    CBlockoutMeshComponent Mesh = Main.GetComponent<CBlockoutMeshComponent>();
    TArray<FEntity> Used;
    for (const FEntity Other : Others)
    {
        const CBlockoutMeshComponent& Each = Other.GetComponent<CBlockoutMeshComponent>();
        TOptional<FBlockoutSolid> Worked =
            Work(Mesh, Space, LBlockoutSolidsLibrary::Transform(Each.Solid, Other.ComputeWorldTransform()), Each.Material, How);
        if (Worked.IsSet())
        {
            Mesh.Solid = MoveTemp(*Worked);
            Used.Add(Other);
        }
        if (Mesh.Solid.Faces.IsEmpty())
        {
            // Nothing is left for the rest to change, so they stay
            break;
        }
    }
    if (Used.IsEmpty())
    {
        return MakeError("None of the other meshes reaches into '{}'.", Main.GetName());
    }
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(How == EBlockoutCombine::Join ? "Join Blockout Meshes" : "Cut Blockout Meshes", EChangeSource::Editor);
    if (Mesh.Solid.Faces.IsEmpty())
    {
        Used.Add(Main);
    }
    else
    {
        Transactions.Modify(Main);
        Main.EditComponent<CBlockoutMeshComponent>().Solid = MoveTemp(Mesh.Solid);
    }
    return DeleteAndEnd(Editor, Used);
}

TResult<void> LBlockoutEditsLibrary::DeleteAndEnd(IEditorContext& Editor, const TArray<FEntity>& Entities)
{
    MTransactions& Transactions = Editor.GetTransactions();
    if (!Entities.IsEmpty())
    {
        const TArray<FString> References = LWorldCommandsLibrary::GetReferences(Entities);
        FCommandArguments Arguments;
        Arguments.SetArgument("entities", FString::Join(References, ","));
        Arguments.SetArgument("keep", "true");
        const TResult<FCommandResult> Deleted = Editor.GetCommands().Run("entity.delete", Arguments, EChangeSource::Editor);
        if (Deleted.IsError())
        {
            (void)Transactions.Cancel();
            return Deleted.GetError();
        }
    }
    Transactions.End();
    return {};
}

TOptional<FBlockoutSolid> LBlockoutEditsLibrary::Work(const CBlockoutMeshComponent& Mesh, const FTransform& Space,
    const FBlockoutSolid& Solid, FAssetId Material, EBlockoutCombine How)
{
    FBlockoutSolid Other = LBlockoutSolidsLibrary::InverseTransform(Solid, Space);
    for (FBlockoutFace& Face : Other.Faces)
    {
        const FAssetId Own = Face.Material.IsValid() ? Face.Material : Material;
        Face.Material = Own == Mesh.Material ? FAssetId() : Own;
    }
    FBlockoutSolid Combined = LBlockoutSolidsLibrary::Combine(Mesh.Solid, Other, How);
    if (How == EBlockoutCombine::Cut && Combined.Points.Num() == Mesh.Solid.Points.Num() && Combined.Faces.Num() == Mesh.Solid.Faces.Num())
    {
        // Boxes that only touch count as reached, but lose nothing
        FVector Min;
        FVector Max;
        FVector OldMin;
        FVector OldMax;
        LBlockoutSolidsLibrary::GetBounds(Combined, Min, Max);
        LBlockoutSolidsLibrary::GetBounds(Mesh.Solid, OldMin, OldMax);
        if ((Min - OldMin).Length() + (Max - OldMax).Length() < 0.1f)
        {
            return {};
        }
    }
    return Combined;
}

void LBlockoutEditsLibrary::Extrude(FBlockoutSolid& Solid, const TArray<int32>& Faces, float Distance)
{
    TArray<int32> Left = Faces;
    while (!Left.IsEmpty())
    {
        const FVector Normal = LBlockoutSolidsLibrary::GetNormal(Solid, Left[0]);
        TArray<int32> Same = {Left[0]};
        TArray<int32> Others;
        for (int32 Index = 1; Index < Left.Num(); ++Index)
        {
            const bool bSame = FVector::DotProduct(LBlockoutSolidsLibrary::GetNormal(Solid, Left[Index]), Normal) > SameWay;
            (bSame ? Same : Others).Add(Left[Index]);
        }
        LBlockoutSolidsLibrary::ExtrudeFaces(Solid, Same, Normal * Distance);
        Left = MoveTemp(Others);
    }
}

TArray<FEntity> LBlockoutEditsLibrary::GatherTouched(IEditorContext& Editor, const FBlockoutSolid& Solid)
{
    FVector Min;
    FVector Max;
    LBlockoutSolidsLibrary::GetBounds(Solid, Min, Max);
    TArray<FEntity> Entities;
    Editor.GetShownWorld().Each<CBlockoutMeshComponent>([&](FEntity Entity, const CBlockoutMeshComponent& Mesh)
    {
        FVector Low;
        FVector High;
        LBlockoutSolidsLibrary::GetBounds(LBlockoutSolidsLibrary::Transform(Mesh.Solid, Entity.ComputeWorldTransform()), Low, High);
        const bool bApart = Low.X >= Max.X || Low.Y >= Max.Y || Low.Z >= Max.Z || High.X <= Min.X || High.Y <= Min.Y || High.Z <= Min.Z;
        if (Entity.IsActive() && !bApart)
        {
            Entities.Add(Entity);
        }
    });
    return Entities;
}

void LBlockoutEditsLibrary::Change(
    IEditorContext& Editor, FEntity Entity, FStringView Title, const TFunction<void(CBlockoutMeshComponent&)>& Change)
{
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(Title, EChangeSource::Editor);
    Transactions.Modify(Entity);
    Change(Entity.EditComponent<CBlockoutMeshComponent>());
    Transactions.End();
}

FEntity LBlockoutEditsLibrary::FindMesh(FEntity Entity)
{
    for (FEntity Each = Entity; Each.IsValid(); Each = Each.GetParent())
    {
        if (Each.HasComponent<CBlockoutMeshComponent>())
        {
            return Each;
        }
        if (!Each.HasComponent<CGeneratedComponent>())
        {
            // Another mesh that hangs from a blockout mesh is no part of it
            break;
        }
    }
    return FEntity();
}

FEntity LBlockoutEditsLibrary::FindSelected(const IEditorContext& Editor)
{
    const FEntity Entity = Editor.GetSelection();
    return Entity.IsValid() && Entity.HasComponent<CBlockoutMeshComponent>() ? Entity : FEntity();
}

TOptional<FBlockoutHit> LBlockoutEditsLibrary::FindFace(FEntity Entity, const FToolViewInput& Input)
{
    const FTransform Space = Entity.ComputeWorldTransform();
    const FVector Start = Space.InverseTransformPosition(Input.RayStart);
    const FVector Direction = Space.InverseTransformPosition(Input.RayStart + Input.RayDirection) - Start;
    return LBlockoutSolidsLibrary::Raycast(Entity.GetComponent<CBlockoutMeshComponent>().Solid, Start, Direction);
}

void LBlockoutEditsLibrary::AddShapes(const FBlockoutPanelData& Data, FColor Color, FColor CutColor, TArray<FDebugShape>& Out)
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
        if (!Parts.Entity.IsValid() || !Parts.Entity.HasComponent<CBlockoutMeshComponent>())
        {
            return;
        }
        const FBlockoutSolid& Solid = Parts.Entity.GetComponent<CBlockoutMeshComponent>().Solid;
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
        if (Draft.Stage == EBlockoutStage::Height && LMathLibrary::Abs(Draft.Height) > 0.0f)
        {
            FVector Middle;
            const FBlockoutSolid Solid = LBlockoutDraftsLibrary::MakeSolid(Data, Middle);
            const FTransform Place(Middle, Draft.Ground.Rotation, FVector::One());
            for (const FBlockoutEdge& Edge : LBlockoutSolidsLibrary::GatherEdges(Solid))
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
            const FVector From = LBlockoutDraftsLibrary::ToWorld(Draft.Ground, Corners[Index]);
            if (Index + 1 < Corners.Num() || !bOpen)
            {
                AddLine(From, LBlockoutDraftsLibrary::ToWorld(Draft.Ground, Corners[(Index + 1) % Corners.Num()]), 2.0f, DraftColor);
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
    const FEntity Shown = Data.Hover.Entity.IsValid() ? Data.Hover.Entity : Data.Main;
    if (!bParts || !Shown.IsValid() || !Shown.HasComponent<CBlockoutMeshComponent>())
    {
        return;
    }
    const FBlockoutSolid& Solid = Shown.GetComponent<CBlockoutMeshComponent>().Solid;
    const FTransform Space = Shown.ComputeWorldTransform();
    for (const FBlockoutEdge& Edge : LBlockoutSolidsLibrary::GatherEdges(Solid))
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
            const TArray<FVector> Lines = LBlockoutSolidsLibrary::GetSection(Solid, *Data.SlicePoint, Data.SliceNormal);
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

#include "Editor/ViewportPanel/Libraries/LViewportEditsLibrary.h"

#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Editor/Common/Libraries/LAssetPlacementLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/PlayChanges/Tools/MPlayChangesTool.h"
#include "Editor/ViewportPanel/Libraries/LViewportCommandsLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportGizmoLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportNavigationLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportSceneLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportSnapsLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Components/CCameraComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

// How far inside the box's edges the corner lines of Snap to Floor start, as a share of its size
static constexpr float FloorInset = 0.1f;

// How many still frames pass after the mouse moved the view before the camera is written
static constexpr int32 PilotQuietFrames = 15;

bool LViewportEditsLibrary::UpdateDrag(FViewportData& Data, MEditor& Editor, const FViewportInput& Input)
{
    // The gizmo works on the selection in the edit world, or the play world while paused
    const FEntity Entity = Editor.GetSelection();
    CTransformComponent* const Transform = Entity.IsValid() ? Entity.FindComponentToEdit<CTransformComponent>() : nullptr;
    const bool bUsable = Transform != nullptr && Data.Tool != EViewportTool::Select
        && (!Editor.IsPlaying() || Editor.GetPlay().IsPaused() || Editor.GetPlay().IsEjected()) && !Data.bFlying && !Data.bOrbiting
        && !Data.bDiscHeld && Editor.GetViewTool().IsEmpty();
    FGizmoDrag& Drag = Data.Drag;
    if (!bUsable)
    {
        // A drag cut short, by Play or a lost selection, still closes its undo step
        EndDrag(Data, Editor);
        return false;
    }
    if (Drag.Part == EGizmoPart::None)
    {
        HoverGizmo(Data, Editor, Input, Entity, *Transform);
    }
    if (Drag.Part == EGizmoPart::None)
    {
        return false;
    }

    // Esc takes the drag back, and does nothing else while a handle is held
    LUILibrary::HoldShortcut("Esc");
    if (LUILibrary::IsShortcutPressed("Esc", true))
    {
        CancelDrag(Data, Editor);
        return true;
    }

    // The drag ends when the button comes up
    if (!Input.bDraggingLeft || Drag.Entities[0].Entity != Entity)
    {
        EndDrag(Data, Editor);
        return true;
    }

    // The first move opens the undo step, while the transform is still as it was
    const FVector2 Mouse = Input.Mouse * Data.Density;
    if (!Drag.bTransaction && (Mouse - Drag.Start).Length() < Data.Density)
    {
        return true;
    }
    if (!Drag.bTransaction && !Editor.IsPlaying())
    {
        const FString What = Drag.Entities.Num() == 1 ? FString(Entity.GetName()) : FString::Format("{} entities", Drag.Entities.Num());
        const TArray<FEntity> Dragged = GetDraggedEntities(Drag);
        BeginEdit(Editor, FString::Format("{} {}", LViewportCommandsLibrary::GetToolTitle(Data.Tool), What), Dragged);
        Drag.bTransaction = true;
    }
    Drag.bMoved = true;

    // Scale writes the local scale; move and rotate the world place
    if (Data.Tool == EViewportTool::Scale)
    {
        Transform->Local.Scale = GetDragScale(Data, Mouse);
        Transform->bTeleport = true;
        ScaleOthers(Drag, Transform->Local.Scale);
    }
    else
    {
        const FTransform World = Data.Tool == EViewportTool::Move ? GetDragMove(Data, Mouse) : GetDragRotation(Data, Mouse);

        // The others go first: the entity is placed under where its parent now is
        MoveOthers(Drag, World, Data.Tool == EViewportTool::Rotate);
        Editor.GetShownWorld().RefreshTransforms();
        SetWorldPlace(Entity, World.Location, World.Rotation);
    }
    Editor.GetShownWorld().RefreshTransforms();
    return true;
}

void LViewportEditsLibrary::MoveOthers(const FGizmoDrag& Drag, const FTransform& World, bool bTurn)
{
    // By the same distance, or around the gizmo by the same turn
    const FTransform& Start = Drag.Entities[0].StartWorld;
    const FQuat Turn = World.Rotation * Start.Rotation.Inverse();
    for (int32 Index = 1; Index < Drag.Entities.Num(); ++Index)
    {
        const FDraggedEntity& Other = Drag.Entities[Index];
        if (!Other.Entity.IsValid())
        {
            continue;
        }
        const FVector Offset = Other.StartWorld.Location - Start.Location;
        if (bTurn)
        {
            SetWorldPlace(Other.Entity, World.Location + Turn.RotateVector(Offset), (Turn * Other.StartWorld.Rotation).GetNormalized());
        }
        else
        {
            SetWorldPlace(Other.Entity, World.Location + Offset);
        }
    }
}

void LViewportEditsLibrary::ScaleOthers(const FGizmoDrag& Drag, const FVector& Scale)
{
    // Each stretches as much as the gizmo's entity did, and the gaps between them too
    const FDraggedEntity& Main = Drag.Entities[0];
    FVector Factor = FVector::One();
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        Factor[Axis] = LMathLibrary::IsNearlyZero(Main.StartLocal.Scale[Axis]) ? 1.0f : Scale[Axis] / Main.StartLocal.Scale[Axis];
    }
    for (int32 Index = 1; Index < Drag.Entities.Num(); ++Index)
    {
        const FDraggedEntity& Other = Drag.Entities[Index];
        if (!Other.Entity.IsValid())
        {
            continue;
        }
        const FVector Offset = Main.StartWorld.Rotation.Inverse().RotateVector(Other.StartWorld.Location - Main.StartWorld.Location);
        SetWorldPlace(Other.Entity, Main.StartWorld.Location + Main.StartWorld.Rotation.RotateVector(Offset * Factor));
        Other.Entity.EditComponent<CTransformComponent>().Local.Scale = Other.StartLocal.Scale * Factor;
    }
}

void LViewportEditsLibrary::HoverGizmo(FViewportData& Data, MEditor& Editor, const FViewportInput& Input, FEntity Entity,
    const CTransformComponent& Transform)
{
    FViewportPane& Pane = Data.GetPane();
    // The handle under the mouse lights up, and a press on it starts a drag
    const FCameraView Camera = Pane.View.GetCameraView();
    const FVector2 Mouse = Input.Mouse * Data.Density;
    const FGizmoFrame Frame = LViewportGizmoLibrary::MakeFrame(
        Camera, Pane.PictureSize, Transform.World, Data.Space, Data.Tool, LViewportGizmoLibrary::HandleLength * Data.Density);
    const TArray<FGizmoShape> Shapes =
        LViewportGizmoLibrary::BuildShapes(Frame, Data.Tool, Camera, Pane.PictureSize, Data.Density, EGizmoPart::None);
    const bool bOrbitClick = Input.bAlt && !Pane.View.GetPose().IsOrthographic();
    const bool bOverPicture = Mouse.X >= 0.0f && Mouse.Y >= 0.0f && Mouse.X <= Pane.PictureSize.X && Mouse.Y <= Pane.PictureSize.Y;
    Data.Hovered = bOrbitClick || !bOverPicture || Input.bDraggingRight || Input.bDraggingMiddle
        ? EGizmoPart::None
        : LViewportGizmoLibrary::HitTest(Shapes, Input.Mouse, LViewportGizmoLibrary::HandleReach);
    if (!Input.bClicked || Data.Hovered == EGizmoPart::None)
    {
        return;
    }
    FGizmoDrag Drag;
    Drag.Part = Data.Hovered;
    Drag.Entities = {FDraggedEntity(Entity, Transform.World, Transform.Local)};
    Drag.Start = Mouse;
    Drag.Frame = Frame;
    Data.Drag = MoveTemp(Drag);

    // The other selected entities follow; one whose parent is selected too follows its parent
    for (const FEntity Other : GetSelectionRoots(Editor))
    {
        if (Other != Entity)
        {
            const CTransformComponent& Place = Other.GetComponent<CTransformComponent>();
            Data.Drag.Entities.Add(FDraggedEntity(Other, Place.World, Place.Local));
        }
    }
}

void LViewportEditsLibrary::CancelDrag(FViewportData& Data, MEditor& Editor)
{
    for (const FDraggedEntity& Dragged : Data.Drag.Entities)
    {
        if (Dragged.Entity.IsValid())
        {
            CTransformComponent& Transform = Dragged.Entity.EditComponent<CTransformComponent>();
            Transform.Local = Dragged.StartLocal;
            Transform.bTeleport = true;
        }
    }
    Editor.GetShownWorld().RefreshTransforms();

    // Everything is as it was, so the undo step closes empty and is not kept
    Data.Drag.bMoved = false;
    EndDrag(Data, Editor);
}

void LViewportEditsLibrary::EndDrag(FViewportData& Data, MEditor& Editor)
{
    if (Data.Drag.bTransaction)
    {
        const TArray<FEntity> Dragged = GetDraggedEntities(Data.Drag);
        EndEdit(Editor, Dragged);
    }
    else if (Data.Drag.bMoved)
    {
        NotePlayChanges(Data, Editor);
    }
    Data.Drag = {};
    Data.Hovered = EGizmoPart::None;
}

void LViewportEditsLibrary::NotePlayChanges(const FViewportData& Data, MEditor& Editor)
{
    // Only what the tool changes: the game may have turned or moved the rest
    for (const FEntity Entity : GetDraggedEntities(Data.Drag))
    {
        const bool bFirst = Entity == Data.Drag.Entities[0].Entity;
        if (Data.Tool == EViewportTool::Move || !bFirst)
        {
            Editor.GetTool<MPlayChangesTool>().Note(Entity, "Transform.Local.Location");
        }
        if (Data.Tool == EViewportTool::Rotate)
        {
            Editor.GetTool<MPlayChangesTool>().Note(Entity, "Transform.Local.Rotation");
        }
        if (Data.Tool == EViewportTool::Scale)
        {
            Editor.GetTool<MPlayChangesTool>().Note(Entity, "Transform.Local.Scale");
        }
    }
}

FTransform LViewportEditsLibrary::GetDragMove(const FViewportData& Data, FVector2 Mouse)
{
    const FViewportPane& Pane = Data.GetPane();
    // Along the handle as it was when the drag started; a square moves across its plane
    const FGizmoDrag& Drag = Data.Drag;
    const FCameraView Camera = Pane.View.GetCameraView();
    const FVector Start = Drag.Entities[0].StartWorld.Location;
    const int32 AxisIndex = LViewportGizmoLibrary::GetAxisIndex(Drag.Part);
    const bool bAxis = LViewportGizmoLibrary::IsAxis(Drag.Part);
    const FVector Across = bAxis ? FVector::Zero() : (LViewportGizmoLibrary::IsPlane(Drag.Part) ? Drag.Frame.Axes[AxisIndex] : Camera.Forward);
    FVector Offset = FVector::Zero();
    if (bAxis)
    {
        const FVector& Axis = Drag.Frame.Axes[AxisIndex];
        Offset = Axis
            * (LViewportGizmoLibrary::GetAxisDistance(Camera, Pane.PictureSize, Start, Axis, Mouse)
                - LViewportGizmoLibrary::GetAxisDistance(Camera, Pane.PictureSize, Start, Axis, Drag.Start));
    }
    else if (const TOptional<FVector> Moved = GetPlaneMove(Data, Across, Mouse))
    {
        Offset = Moved.GetValue();
    }
    FTransform World = Drag.Entities[0].StartWorld;
    World.Location = Start + Offset;
    if (!LViewportSnapsLibrary::IsOn(Data, EViewportSnap::Location))
    {
        return World;
    }
    const float Step = LViewportSnapsLibrary::GetSize(Data, EViewportSnap::Location);

    // Along world axes the place lands on the snap grid; along the selection's own, whole steps
    if (Data.Space == EGizmoSpace::World)
    {
        for (int32 Index = 0; Index < 3; ++Index)
        {
            if (bAxis ? Index == AxisIndex : LMathLibrary::Abs(Across[Index]) < 0.99f)
            {
                World.Location[Index] = LViewportGizmoLibrary::Snap(World.Location[Index], Step);
            }
        }
        return World;
    }
    World.Location = Start;
    for (const FVector& Axis : Drag.Frame.Axes)
    {
        World.Location += Axis * LViewportGizmoLibrary::Snap(FVector::DotProduct(Offset, Axis), Step);
    }
    return World;
}

FTransform LViewportEditsLibrary::GetDragRotation(FViewportData& Data, FVector2 Mouse)
{
    // The angle from the start, followed across the half turn, so several turns add up
    FGizmoDrag& Drag = Data.Drag;
    FTransform World = Drag.Entities[0].StartWorld;
    if (!LViewportGizmoLibrary::IsRing(Drag.Part))
    {
        return World;
    }
    const FVector& Axis = Drag.Frame.Axes[LViewportGizmoLibrary::GetAxisIndex(Drag.Part)];
    Drag.Degrees = LViewportGizmoLibrary::Unwrap(Drag.Degrees,
        LMathLibrary::RadiansToDegrees(LViewportGizmoLibrary::GetRingAngle(
            Data.GetPane().View.GetCameraView(), Data.GetPane().PictureSize, World.Location, Axis, Drag.Start, Mouse)));
    const float Degrees = LViewportSnapsLibrary::IsOn(Data, EViewportSnap::Rotation)
        ? LViewportGizmoLibrary::Snap(Drag.Degrees, LViewportSnapsLibrary::GetSize(Data, EViewportSnap::Rotation))
        : Drag.Degrees;
    World.Rotation = (FQuat::FromAxisAngle(Axis, LMathLibrary::DegreesToRadians(Degrees)) * World.Rotation).GetNormalized();
    return World;
}

FVector LViewportEditsLibrary::GetDragScale(const FViewportData& Data, FVector2 Mouse)
{
    const FViewportPane& Pane = Data.GetPane();
    // Along the selection's own axes: a handle stretches one, a square two, the middle all
    const FGizmoDrag& Drag = Data.Drag;
    const FCameraView Camera = Pane.View.GetCameraView();
    const FVector Start = Drag.Entities[0].StartWorld.Location;
    const FVector& StartScale = Drag.Entities[0].StartLocal.Scale;
    const int32 AxisIndex = LViewportGizmoLibrary::GetAxisIndex(Drag.Part);
    const float Length = LMathLibrary::Max(Drag.Frame.Length, 1.0e-3f);
    FVector Scale = StartScale;
    if (Drag.Part == EGizmoPart::Center)
    {
        Scale = StartScale * LMathLibrary::Max(1.0f - (Mouse.Y - Drag.Start.Y) / (100.0f * Data.Density), 0.01f);
    }
    else if (LViewportGizmoLibrary::IsAxis(Drag.Part))
    {
        const FVector& Axis = Drag.Frame.Axes[AxisIndex];
        const float Stretch = LViewportGizmoLibrary::GetAxisDistance(Camera, Pane.PictureSize, Start, Axis, Mouse)
            - LViewportGizmoLibrary::GetAxisDistance(Camera, Pane.PictureSize, Start, Axis, Drag.Start);
        Scale[AxisIndex] = StartScale[AxisIndex] * LMathLibrary::Max(1.0f + Stretch / Length, 0.01f);
    }
    else if (LViewportGizmoLibrary::IsPlane(Drag.Part))
    {
        const FVector Diagonal = (Drag.Frame.Axes[(AxisIndex + 1) % 3] + Drag.Frame.Axes[(AxisIndex + 2) % 3]).GetSafeNormal();
        if (const TOptional<FVector> Moved = GetPlaneMove(Data, Drag.Frame.Axes[AxisIndex], Mouse))
        {
            const float Factor = LMathLibrary::Max(1.0f + FVector::DotProduct(Moved.GetValue(), Diagonal) / Length, 0.01f);
            for (const int32 Index : {(AxisIndex + 1) % 3, (AxisIndex + 2) % 3})
            {
                Scale[Index] = StartScale[Index] * Factor;
            }
        }
    }
    if (LViewportSnapsLibrary::IsOn(Data, EViewportSnap::Scale))
    {
        const float Step = LViewportSnapsLibrary::GetSize(Data, EViewportSnap::Scale);
        for (int32 Index = 0; Index < 3; ++Index)
        {
            Scale[Index] = LMathLibrary::Max(LViewportGizmoLibrary::Snap(Scale[Index], Step), Step);
        }
    }
    return Scale;
}

TOptional<FVector> LViewportEditsLibrary::GetPlaneMove(const FViewportData& Data, const FVector& Across, FVector2 Mouse)
{
    const FViewportPane& Pane = Data.GetPane();
    const FCameraView Camera = Pane.View.GetCameraView();
    const FVector Start = Data.Drag.Entities[0].StartWorld.Location;
    const TOptional<FVector> From = LViewportGizmoLibrary::GetPlanePoint(Camera, Pane.PictureSize, Start, Across, Data.Drag.Start);
    const TOptional<FVector> To = LViewportGizmoLibrary::GetPlanePoint(Camera, Pane.PictureSize, Start, Across, Mouse);
    if (!From.IsSet() || !To.IsSet())
    {
        return {};
    }
    return To.GetValue() - From.GetValue();
}

TResult<FCommandResult> LViewportEditsLibrary::SnapToFloor(MEditor& Editor)
{
    // The selected entities whose parents are not selected, each resting on what is below
    const TArray<FEntity> Roots = GetSelectionRoots(Editor);
    if (Roots.IsEmpty())
    {
        return MakeError("Select an entity with a transform first.");
    }

    // A mesh still loading would leave its bottom out of the box, so the snap waits
    FVector Min;
    FVector Max;
    bool bLoading = false;
    (void)LViewportSceneLibrary::GetBounds(Editor, Roots, Min, Max, bLoading);
    if (bLoading)
    {
        return MakeError("The selection's meshes are still loading; try again in a moment.");
    }
    TSet<FEntity> Ignored;
    for (const FEntity Root : Roots)
    {
        Ignored.Add(Root);
    }
    BeginEdit(Editor, "Snap to Floor", Roots);
    TArray<FEntity> Resting;
    for (const FEntity Root : Roots)
    {
        // The box of its meshes, or its place alone while it has none
        const FVector Location = Root.GetComponent<CTransformComponent>().World.Location;
        if (!LViewportSceneLibrary::GetEntityBounds(Editor, Root, Min, Max, bLoading))
        {
            Min = Location;
            Max = Location;
        }
        if (const TOptional<float> Floor = FindFloor(Editor, Min, Max, Ignored))
        {
            SetWorldPlace(Root, FVector(Location.X, Location.Y, Location.Z + Floor.GetValue() - Min.Z));
            Resting.Add(Root);
        }
    }

    // With nothing moved the undo step is empty, and so it is not kept
    EndEdit(Editor, Resting);
    if (Resting.IsEmpty())
    {
        return FCommandResult("Nothing below the selection to rest on.");
    }
    const FString What = Resting.Num() == 1 ? FString::Format("'{}'", Resting[0].GetName()) : FString::Format("{} entities", Resting.Num());
    return FCommandResult(FString::Format("Snapped {} to the floor.", What), Resting[0].GetNumber());
}

void LViewportEditsLibrary::Pilot(FViewportData& Data, MEditor& Editor, FEntity Camera)
{
    const CCameraComponent* const Lens = Camera.IsValid() ? Camera.FindComponent<CCameraComponent>() : nullptr;
    const CTransformComponent* const Transform = Camera.IsValid() ? Camera.FindComponent<CTransformComponent>() : nullptr;
    if (Lens == nullptr || Transform == nullptr || Editor.IsPlaying())
    {
        return;
    }
    Data.Piloted = Camera.GetId();
    Data.PilotPane = Data.CurrentPane;
    FViewportPane& Pane = Data.GetPane();

    // A perspective camera: the view looks from its eye, through the same lens
    const FTransform& Placed = Transform->World;
    if (Lens->Projection == ECameraProjection::Perspective)
    {
        Pane.View.LookFrom(Placed.Location, Placed.Rotation.RotateVector(FVector::Forward()));
        Pane.View.SetFieldOfView(Lens->FieldOfView);
        Data.PilotPose = Pane.View.GetPose();
        return;
    }

    // A camera of the 2D plane looks down it, with its size on the picture's shorter side
    if (!Pane.View.GetPose().IsOrthographic())
    {
        LViewportNavigationLibrary::SetPlaneView(Data, Editor);
    }
    FEditorViewPose Pose = Pane.View.GetPose();
    Pose.Target = Placed.Location;
    const float Shorter = LMathLibrary::Min(Pane.PictureSize.X, Pane.PictureSize.Y);
    if (Shorter >= 1.0f)
    {
        Pose.PixelsPerCentimeter = Shorter / LMathLibrary::Max(Lens->ViewSize, 1.0f);
    }
    else
    {
        const FEntityId Id = Camera.GetId();
        Data.WaitingLook = [&Data, &Editor, Id]()
        {
            if (Data.Piloted == Id)
            {
                Pilot(Data, Editor, Editor.GetShownWorld().FindById(Id));
            }
        };
    }
    Pane.View.MoveTo(Pose);
    Data.PilotPose = Pane.View.GetPose();
}

void LViewportEditsLibrary::StopPiloting(FViewportData& Data)
{
    Data.Piloted = FEntityId();
    MEditorViewCamera& PilotView = Data.Panes.IsValidIndex(Data.PilotPane) ? Data.Panes[Data.PilotPane].View : Data.GetPane().View;
    PilotView.SetFieldOfView(MEditorViewCamera::DefaultFieldOfView);
}

void LViewportEditsLibrary::UpdatePilot(FViewportData& Data, MEditor& Editor, bool bMouseMoving)
{
    FViewportPane& Pane = Data.GetPane();
    if (!Data.Piloted.IsValid())
    {
        return;
    }

    // Only the pane that piloted moves the camera; a view switched to the other type lets it go
    const FEntity Camera = Editor.IsPlaying() ? FEntity() : Editor.GetShownWorld().FindById(Data.Piloted);
    const CCameraComponent* const Lens = Camera.IsValid() ? Camera.FindComponent<CCameraComponent>() : nullptr;
    if (Lens == nullptr || !Camera.HasComponent<CTransformComponent>() || Data.CurrentPane != Data.PilotPane
        || (Lens->Projection == ECameraProjection::Perspective) == Pane.View.GetPose().IsOrthographic())
    {
        StopPiloting(Data);
        return;
    }
    if (bMouseMoving || Data.WaitingLook.IsSet() || Pane.View.IsMoving())
    {
        Data.PilotStillFrames = 0;
        return;
    }
    if (Data.PilotStillFrames < PilotQuietFrames)
    {
        ++Data.PilotStillFrames;
        return;
    }

    // A pose that shows what the camera already sees writes nothing
    if (IsSameShot(Pane.View.GetPose(), Data.PilotPose))
    {
        Data.PilotPose = Pane.View.GetPose();
        return;
    }
    const FEntity Piloted[] = {Camera};
    BeginEdit(Editor, FString::Format("Look Through {}", Camera.GetName()), Piloted);
    WriteCamera(Data, Editor.GetTransactions(), Camera);
    EndEdit(Editor, Piloted);
    Data.PilotPose = Pane.View.GetPose();
}

TResult<FCommandResult> LViewportEditsLibrary::CreateCameraFromView(FViewportData& Data, MEditor& Editor)
{
    if (Editor.IsPlaying())
    {
        return MakeError("Cameras are made from the view while editing: press Stop first.");
    }

    // One undo step: the entity, its camera, and its place and lens
    BeginEdit(Editor, "Add Camera Here", {});
    FCommandArguments Create = FCommandArguments().SetArgument("name", "Camera");
    if (const FEntity Root = LAssetPlacementLibrary::FindPrefabRoot(Editor); Root.IsValid())
    {
        Create.SetArgument("parent", LWorldCommandsLibrary::GetReference(Root));
    }
    const TOptional<FCommandResult> Created = Editor.RunCommand("entity.create", Create);
    const FEntity Camera = Created.IsSet() ? LWorldCommandsLibrary::GetResultEntity(Editor.GetTransactions().GetWorld(), *Created) : FEntity();
    if (!Camera.IsValid()
        || !Editor
            .RunCommand("component.add",
                FCommandArguments().SetArgument("entity", LWorldCommandsLibrary::GetReference(Camera)).SetArgument("component", "Camera"))
            .IsSet())
    {
        // A bare entity made on the way is taken away again, which leaves the undo step empty
        if (Camera.IsValid())
        {
            Editor.RunCommand("entity.delete", FCommandArguments().SetArgument("entities", LWorldCommandsLibrary::GetReference(Camera)));
        }
        Editor.GetTransactions().End();
        return MakeError("The camera could not be made.");
    }
    WriteCamera(Data, Editor.GetTransactions(), Camera);
    const FEntity Made[] = {Camera};
    EndEdit(Editor, Made);
    Editor.Select(Camera);
    return FCommandResult(FString::Format("'{}' sees what the view sees.", Camera.GetName()), Camera.GetNumber());
}

void LViewportEditsLibrary::BeginEdit(MEditor& Editor, FStringView Title, TArrayView<const FEntity> Entities)
{
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(Title, EChangeSource::Editor);
    for (const FEntity Entity : Entities)
    {
        Transactions.Modify(Entity);
    }
}

void LViewportEditsLibrary::EndEdit(MEditor& Editor, TArrayView<const FEntity> Entities)
{
    MTransactions& Transactions = Editor.GetTransactions();
    const TArray<FString> References = LWorldCommandsLibrary::GetReferences(Entities);
    for (int32 Index = 0; Index < Entities.Num(); ++Index)
    {
        const FEntity Entity = Entities[Index];
        const CTransformComponent* const Transform = Entity.IsValid() ? Entity.FindComponent<CTransformComponent>() : nullptr;
        if (Transform == nullptr)
        {
            continue;
        }
        const FTransform& Local = Transform->Local;
        const FString& Reference = References[Index];
        Transactions.AddCommand(
            FString::Format("property.set --entity={} --path=Transform.Local.Location --value=[{}, {}, {}]", Reference,
                Local.Location.X, Local.Location.Y, Local.Location.Z));
        Transactions.AddCommand(
            FString::Format("property.set --entity={} --path=Transform.Local.Rotation --value=[{}, {}, {}, {}]",
                Reference, Local.Rotation.X, Local.Rotation.Y, Local.Rotation.Z, Local.Rotation.W));
        Transactions.AddCommand(
            FString::Format("property.set --entity={} --path=Transform.Local.Scale --value=[{}, {}, {}]", Reference,
                Local.Scale.X, Local.Scale.Y, Local.Scale.Z));
    }
    Editor.GetShownWorld().RefreshTransforms();

    // An undo in the middle of an edit already closed it
    if (Transactions.IsOpen())
    {
        Transactions.End();
    }
}

void LViewportEditsLibrary::WriteCamera(const FViewportData& Data, MTransactions& Transactions, FEntity Camera)
{
    const FViewportPane& Pane = Data.GetPane();
    // Where the view ends up, with its lens
    ENGINE_CHECK(Transactions.IsOpen());
    const FEditorViewPose& Final = Pane.View.GetFinalPose();
    CCameraComponent& Lens = Camera.EditComponent<CCameraComponent>();
    const FString Reference = LWorldCommandsLibrary::GetReference(Camera);
    const ECameraProjection Projection = Final.IsOrthographic() ? ECameraProjection::Orthographic : ECameraProjection::Perspective;
    if (Lens.Projection != Projection)
    {
        Lens.Projection = Projection;
        Transactions.AddCommand(FString::Format("property.set --entity={} --path=Camera.Projection --value={}",
            Reference, Final.IsOrthographic() ? "Orthographic" : "Perspective"));
    }

    // In perspective: at the eye, turned as the view is, without roll
    if (!Final.IsOrthographic())
    {
        SetWorldPlace(Camera, Final.GetEye(), Final.GetRotation());
        if (Lens.FieldOfView != Pane.View.GetFieldOfView())
        {
            Lens.FieldOfView = Pane.View.GetFieldOfView();
            Transactions.AddCommand(FString::Format(
                "property.set --entity={} --path=Camera.FieldOfView --value={}", Reference, Lens.FieldOfView));
        }
        return;
    }

    // Flat: at the point the view centers on, facing as the view does
    SetWorldPlace(Camera, Final.Target, Final.GetRotation());
    if (const float Shorter = LMathLibrary::Min(Pane.PictureSize.X, Pane.PictureSize.Y);
        Shorter > 0.0f && Lens.ViewSize != Shorter / Final.PixelsPerCentimeter)
    {
        Lens.ViewSize = Shorter / Final.PixelsPerCentimeter;
        Transactions.AddCommand(FString::Format("property.set --entity={} --path=Camera.ViewSize --value={}", Reference, Lens.ViewSize));
    }
}

void LViewportEditsLibrary::SetWorldPlace(FEntity Entity, const FVector& Location, const TOptional<FQuat>& Rotation)
{
    CTransformComponent& Transform = Entity.EditComponent<CTransformComponent>();
    const FTransform World = FTransform(Location, Rotation.IsSet() ? Rotation.GetValue() : Transform.World.Rotation, Transform.World.Scale);
    const FTransform Local = Entity.HasSpace() ? World.GetRelativeTo(Entity.ComputeSpace()) : World;
    Transform.Local.Location = Local.Location;
    if (Rotation.IsSet())
    {
        Transform.Local.Rotation = Local.Rotation;
    }
    Transform.bTeleport = true;
}

TOptional<float> LViewportEditsLibrary::FindFloor(MEditor& Editor, const FVector& Min, const FVector& Max, const TSet<FEntity>& Ignored)
{
    // The middle and four corners a little inside the edges, each straight down
    const FVector Inset = (Max - Min) * FloorInset;
    const FVector Middle = (Min + Max) * 0.5f;
    const FVector2 Points[] = {FVector2(Middle.X, Middle.Y), FVector2(Min.X + Inset.X, Min.Y + Inset.Y),
        FVector2(Max.X - Inset.X, Min.Y + Inset.Y), FVector2(Max.X - Inset.X, Max.Y - Inset.Y), FVector2(Min.X + Inset.X, Max.Y - Inset.Y)};
    TArray<float> Hits;
    for (const FVector2 Point : Points)
    {
        const FViewRay Down = FViewRay(FVector(Point.X, Point.Y, Max.Z + 1.0f), FVector(0.0f, 0.0f, -1.0f));
        if (const TOptional<FMeshHit> Hit = LViewportSceneLibrary::TraceMeshes(Editor, Editor.GetShownWorld(), Down, Ignored, true))
        {
            Hits.Add(Hit->Location.Z);
        }
    }
    return PickFloor(Hits, Min.Z);
}

TOptional<float> LViewportEditsLibrary::PickFloor(TArrayView<const float> Hits, float MinZ)
{
    TOptional<float> Highest;
    for (const float Hit : Hits)
    {
        if (!Highest.IsSet() || Hit > Highest.GetValue())
        {
            Highest = Hit;
        }
    }

    // The ground, when the box is not already below it by more than a centimeter
    if (!Highest.IsSet() && MinZ > -1.0f)
    {
        Highest = 0.0f;
    }
    return Highest;
}

bool LViewportEditsLibrary::IsSameShot(const FEditorViewPose& A, const FEditorViewPose& B)
{
    // A hundredth of a centimeter, and a ten-thousandth of the zoom or of a direction
    static constexpr float Near = 0.01f;
    if (A.View != B.View)
    {
        return false;
    }
    if (A.IsOrthographic())
    {
        return A.Target.Equals(B.Target, Near)
            && LMathLibrary::Abs(A.PixelsPerCentimeter - B.PixelsPerCentimeter) <= A.PixelsPerCentimeter * 1.0e-4f;
    }
    return A.GetEye().Equals(B.GetEye(), Near) && A.GetForward().Equals(B.GetForward(), 1.0e-4f);
}

TArray<FEntity> LViewportEditsLibrary::GetSelectionRoots(const MEditor& Editor)
{
    TArray<FEntity> Roots;
    for (const FEntity Entity : Editor.GetSelectedEntities())
    {
        bool bParentSelected = false;
        for (FEntity Parent = Entity.GetParent(); Parent.IsValid() && !bParentSelected; Parent = Parent.GetParent())
        {
            bParentSelected = Editor.IsSelected(Parent);
        }
        if (!bParentSelected && Entity.HasComponent<CTransformComponent>())
        {
            Roots.Add(Entity);
        }
    }
    return Roots;
}

TArray<FEntity> LViewportEditsLibrary::GetDraggedEntities(const FGizmoDrag& Drag)
{
    TArray<FEntity> Entities;
    for (const FDraggedEntity& Dragged : Drag.Entities)
    {
        Entities.Add(Dragged.Entity);
    }
    return Entities;
}

#pragma once

#include "Commands/MCommands.h"
#include "CoreMinimal.h"
#include "ViewportPanel/Data/FViewportData.h"

// The viewport's changes to the world: the gizmo's drag, which moves, turns and scales the
// selection with snapping and carries the other selected entities along; Snap to Floor; the
// piloted camera following the view; and a camera made from the view. Each change is one undo
// step, written to History as property.set lines
//
//     const bool bGizmo = FViewportEdits::UpdateDrag(Data, Editor, Input);
//     FViewportEdits::UpdatePilot(Data, Editor, Input.bDraggingLeft || Input.bDraggingRight || Input.bDraggingMiddle || Input.Wheel != 0.0f);
class FViewportEdits final
{
public: // Functions
    FViewportEdits() = delete;

    /** Starts, follows and ends a drag of the gizmo, one undo step per drag; true while the mouse works the gizmo */
    [[nodiscard]] static bool UpdateDrag(FViewportData& Data, class MEditor& Editor, const FViewportInput& Input);

    /** Moves each selected entity up or down until its box rests on the highest mesh under it, or on the ground when no mesh is there; one undo step */
    static TResult<FCommandResult> SnapToFloor(class MEditor& Editor);

    /** Looks through the camera entity Camera from the current pane: a perspective camera from its eye with its field of view, any other down the 2D plane with its size on the picture's shorter side. Moving the view then moves the camera */
    static void Pilot(FViewportData& Data, class MEditor& Editor, MEntity Camera);

    /** Stops piloting; the camera stays where the view left it, and the pane that piloted gets its own field of view back */
    static void StopPiloting(FViewportData& Data);

    /** Writes the view into the piloted camera, one undo step, once a drag or a turn of the wheel ended and the view has stood still for a moment; bMouseMoving is true while a mouse button or the wheel moves the view. Making another pane active, or a view that leaves the camera's kind of projection, stops piloting */
    static void UpdatePilot(FViewportData& Data, class MEditor& Editor, bool bMouseMoving);

    /** Adds a camera that sees what the view sees, with the same lens, and selects it; in a prefab's tab it goes under the prefab's root */
    static TResult<FCommandResult> CreateCameraFromView(FViewportData& Data, class MEditor& Editor);

    /** Places the camera entity Camera where the view's final pose looks from, with the view's lens: its field of view in perspective, its size on the picture's shorter side otherwise; each lens change goes into Transactions' open step as a property.set line */
    static void WriteCamera(const FViewportData& Data, class MTransactions& Transactions, MEntity Camera);

    /** The height of the floor under the box from Min to Max: the highest that TraceDown, which gives the height where a line straight down meets something, finds for five lines from just above the box, else the ground when it is under the box. Unset when there is nothing to rest on */
    [[nodiscard]] static TOptional<float> FindFloor(const FVector& Min, const FVector& Max, const TFunction<TOptional<float>(const FViewRay&)>& TraceDown);

private:
    /** Opens the undo step Title, keeping how Entities and their children were */
    static void BeginEdit(class MEditor& Editor, FStringView Title, TArrayView<const MEntity> Entities);

    /** Writes a property.set line for each transform part of Entities, brings the world's transforms up to date and closes the undo step */
    static void EndEdit(class MEditor& Editor, TArrayView<const MEntity> Entities);

    /** Moves Entity to the world point Location and, when it is set, turns it to the world rotation Rotation, through its local transform under its parent */
    static void SetWorldPlace(MEntity Entity, const FVector& Location, const TOptional<FQuat>& Rotation = {});

    /** True when a camera placed at A sees what one placed at B sees: the same eye and direction in perspective, the same center and zoom in a flat view */
    [[nodiscard]] static bool IsSameShot(const FEditorViewPose& A, const FEditorViewPose& B);

    /** The selected entities with a transform whose parents are not selected too */
    [[nodiscard]] static TArray<MEntity> GetSelectionRoots(const class MEditor& Editor);

    /** The entities Drag changes, the gizmo's first */
    [[nodiscard]] static TArray<MEntity> GetDraggedEntities(const FGizmoDrag& Drag);
};

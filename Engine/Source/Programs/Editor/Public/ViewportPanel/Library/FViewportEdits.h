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
//     FViewportEdits::UpdatePilot(Data, Editor, Input.bDraggingLeft || Input.bDraggingRight || Input.bDraggingMiddle ||
// Input.Wheel != 0.0f);
class FViewportEdits final
{
public: // Functions
    FViewportEdits() = delete;

    /** Starts, follows and ends a drag of the gizmo, one undo step per drag; true while the mouse works the gizmo */
    [[nodiscard]] static bool UpdateDrag(FViewportData& Data, class MEditor& Editor, const FViewportInput& Input);

    /**
     * Moves each selected entity up or down until its box rests on the highest mesh under it, or on the ground when no
     * mesh is there; one undo step
     */
    static TResult<FCommandResult> SnapToFloor(class MEditor& Editor);

    /** Looks through the camera entity Camera from the current pane, with its lens; moving the view then moves the camera */
    static void Pilot(FViewportData& Data, class MEditor& Editor, MEntity Camera);

    /** Stops piloting; the camera stays where the view left it, and the pane that piloted gets its own field of view back */
    static void StopPiloting(FViewportData& Data);

    /**
     * Writes the view into the piloted camera, one undo step, once the view stood still after a move; bMouseMoving is
     * true while the mouse moves it. Stops piloting when the pane or projection changes
     */
    static void UpdatePilot(FViewportData& Data, class MEditor& Editor, bool bMouseMoving);

    /** Adds a camera that sees what the view sees, with the same lens, and selects it; in a prefab's tab it goes under the prefab's root */
    static TResult<FCommandResult> CreateCameraFromView(FViewportData& Data, class MEditor& Editor);

    /** Places the camera entity Camera at the view's final pose, with the view's lens, inside the open step of Transactions */
    static void WriteCamera(const FViewportData& Data, class MTransactions& Transactions, MEntity Camera);

    /** The height a box with its bottom at MinZ rests on: the highest of the downward Hits, else the ground below it; unset for nothing */
    [[nodiscard]] static TOptional<float> PickFloor(TArrayView<const float> Hits, float MinZ);

private:
    /** Lights the gizmo handle under the mouse, and starts a drag of the selected Entity when it is pressed */
    static void HoverGizmo(FViewportData& Data, class MEditor& Editor, const FViewportInput& Input, MEntity Entity,
        const struct FTransformComponent& Transform);

    /** Notes where a drag in the play world left the entities, for Stop to offer */
    static void NotePlayChanges(const FViewportData& Data, class MEditor& Editor);

    /** Takes the gizmo's drag back, so what it moved is where it was */
    static void CancelDrag(FViewportData& Data, class MEditor& Editor);

    /** Ends the gizmo's drag, closing its undo step when one is open */
    static void EndDrag(FViewportData& Data, class MEditor& Editor);

    /** The dragged entity's world transform for a move to Mouse, in pixels of the picture, snapped */
    [[nodiscard]] static FTransform GetDragMove(const FViewportData& Data, FVector2 Mouse);

    /** The dragged entity's world transform for a turn of a ring to Mouse, snapped; keeps the turned angle in the drag */
    [[nodiscard]] static FTransform GetDragRotation(FViewportData& Data, FVector2 Mouse);

    /** The dragged entity's local scale for a stretch to Mouse, snapped */
    [[nodiscard]] static FVector GetDragScale(const FViewportData& Data, FVector2 Mouse);

    /** Takes the other dragged entities along as the gizmo's entity goes to World: by the same distance, or with bTurn by the same turn around it */
    static void MoveOthers(const FGizmoDrag& Drag, const FTransform& World, bool bTurn);

    /** Stretches the other dragged entities, and the gaps between them, as much as Scale stretched the gizmo's entity */
    static void ScaleOthers(const FGizmoDrag& Drag, const FVector& Scale);

    /** How far the drag moved across the plane through its start that faces Across; unset when the eye looks along the plane */
    [[nodiscard]] static TOptional<FVector> GetPlaneMove(const FViewportData& Data, const FVector& Across, FVector2 Mouse);

    /** Opens the undo step Title, keeping how Entities and their children were */
    static void BeginEdit(class MEditor& Editor, FStringView Title, TArrayView<const MEntity> Entities);

    /** Writes a property.set line for each transform part of Entities, brings the world's transforms up to date and closes the undo step */
    static void EndEdit(class MEditor& Editor, TArrayView<const MEntity> Entities);

    /**
     * Moves Entity to the world point Location and, when it is set, turns it to the world rotation Rotation, through
     * its local transform under its parent
     */
    static void SetWorldPlace(MEntity Entity, const FVector& Location, const TOptional<FQuat>& Rotation = {});

    /**
     * The floor under the box from Min to Max: the highest mesh met by five lines down, leaving out Ignored and their
     * children, else the ground; unset for nothing
     */
    [[nodiscard]] static TOptional<float> FindFloor(
        class MEditor& Editor, const FVector& Min, const FVector& Max, TArrayView<const MEntity> Ignored);

    /**
     * True when a camera placed at A sees what one placed at B sees: the same eye and direction in perspective, the
     * same center and zoom in a flat view
     */
    [[nodiscard]] static bool IsSameShot(const FEditorViewPose& A, const FEditorViewPose& B);

    /** The selected entities with a transform whose parents are not selected too */
    [[nodiscard]] static TArray<MEntity> GetSelectionRoots(const class MEditor& Editor);

    /** The entities Drag changes, the gizmo's first */
    [[nodiscard]] static TArray<MEntity> GetDraggedEntities(const FGizmoDrag& Drag);
};

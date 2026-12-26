#pragma once

#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"
#include "Editor/ViewportPanel/Types/FViewportData.h"

// The viewport's changes to the world: gizmo drags, Snap to Floor, piloting and cameras
class LViewportEditsLibrary final
{
public: // Functions
    LViewportEditsLibrary() = delete;

    /** Starts, follows and ends a drag of the gizmo; true while the mouse works the gizmo */
    [[nodiscard]] static bool UpdateDrag(FViewportData& Data, class MEditor& Editor, const FViewportInput& Input);

    /** Moves each selected entity vertically until its box rests on the highest mesh or ground */
    static TResult<FCommandResult> SnapToFloor(class MEditor& Editor);

    /** Looks through the camera entity Camera from the current pane */
    static void Pilot(FViewportData& Data, class MEditor& Editor, FEntity Camera);

    /** Stops piloting; the camera stays put and the pane gets its own field of view back */
    static void StopPiloting(FViewportData& Data);

    /** Writes the view into the piloted camera once the view stood still */
    static void UpdatePilot(FViewportData& Data, class MEditor& Editor, bool bMouseMoving);

    /** Adds a camera with the view's lens and selects it; in a prefab tab it goes under the root */
    static TResult<FCommandResult> CreateCameraFromView(FViewportData& Data, class MEditor& Editor);

    /** Places the camera entity Camera at the view's final pose and lens in the open undo step */
    static void WriteCamera(const FViewportData& Data, class MTransactions& Transactions, FEntity Camera);

    /** The height a box with its bottom at MinZ rests on; unset for nothing */
    [[nodiscard]] static TOptional<float> PickFloor(TArrayView<const float> Hits, float MinZ);

private:
    /** Lights the gizmo handle under the mouse, and starts a drag when it is pressed */
    static void HoverGizmo(FViewportData& Data, class MEditor& Editor, const FViewportInput& Input, FEntity Entity,
        const struct CTransformComponent& Transform);

    /** Notes where a drag in the play world left the entities, for Stop to offer */
    static void NotePlayChanges(const FViewportData& Data, class MEditor& Editor);

    /** Takes the gizmo's drag back, so what it moved is where it was */
    static void CancelDrag(FViewportData& Data, class MEditor& Editor);

    /** Ends the gizmo's drag, closing its undo step when one is open */
    static void EndDrag(FViewportData& Data, class MEditor& Editor);

    /** The dragged entity's world transform for a move to Mouse, in pixels of the picture, snapped */
    [[nodiscard]] static FTransform GetDragMove(const FViewportData& Data, FVector2 Mouse);

    /** The dragged entity's snapped world transform for a ring turn to Mouse */
    [[nodiscard]] static FTransform GetDragRotation(FViewportData& Data, FVector2 Mouse);

    /** The dragged entity's local scale for a stretch to Mouse, snapped */
    [[nodiscard]] static FVector GetDragScale(const FViewportData& Data, FVector2 Mouse);

    /** Takes the other dragged entities along as the gizmo's entity goes to World */
    static void MoveOthers(const FGizmoDrag& Drag, const FTransform& World, bool bTurn);

    /** Stretches the other dragged entities, and the gaps between them, as much as Scale */
    static void ScaleOthers(const FGizmoDrag& Drag, const FVector& Scale);

    /** How far the drag moved across the plane facing Across; unset when the eye looks along it */
    [[nodiscard]] static TOptional<FVector> GetPlaneMove(const FViewportData& Data, const FVector& Across, FVector2 Mouse);

    /** Opens the undo step Title, keeping how Entities and their children were */
    static void BeginEdit(class MEditor& Editor, FStringView Title, TArrayView<const FEntity> Entities);

    /** Writes a property.set line for each transform part of Entities and closes the undo step */
    static void EndEdit(class MEditor& Editor, TArrayView<const FEntity> Entities);

    /** Moves Entity to the world point Location and optionally turns it to Rotation */
    static void SetWorldPlace(FEntity Entity, const FVector& Location, const TOptional<FQuat>& Rotation = {});

    /** The floor under the box from Min to Max, skipping Ignored and their children */
    [[nodiscard]] static TOptional<float> FindFloor(
        class MEditor& Editor, const FVector& Min, const FVector& Max, TArrayView<const FEntity> Ignored);

    /** True when cameras placed at A and B see the same thing */
    [[nodiscard]] static bool IsSameShot(const FEditorViewPose& A, const FEditorViewPose& B);

    /** The selected entities with a transform whose parents are not selected too */
    [[nodiscard]] static TArray<FEntity> GetSelectionRoots(const class MEditor& Editor);

    /** The entities Drag changes, the gizmo's first */
    [[nodiscard]] static TArray<FEntity> GetDraggedEntities(const FGizmoDrag& Drag);
};

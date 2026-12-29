#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/OutlineHandles/Types/FOutlineHandlesData.h"

// The handles of the outlines of the selected entity in the viewport: every visible property with the marker Outline has
// them, one undo step for each click or drag
class LOutlineHandlesLibrary final
{
public: // Functions
    LOutlineHandlesLibrary() = delete;

    /** Works the handles with Input; true when they take the button */
    static bool HandleInput(FOutlineHandlesData& Data, class IEditorContext& Editor, const struct FToolViewInput& Input);

    /** The outlines and their points */
    static void AddShapes(const FOutlineHandlesData& Data, const class IEditorContext& Editor, FColor Color, TArray<struct FDebugShape>& Out);

private: // Functions
    /** Calls Visit with each outline of Entity: its component, its property and its points, or a square to begin with while there are none */
    static void ForEachOutline(FEntity Entity, const TFunction<void(const struct FComponentType&, const struct FPropertyInfo&, const TArray<FVector2>&)>& Visit);

    /** The place under the mouse: a point before a side */
    [[nodiscard]] static FOutlineSpot FindSpot(FEntity Entity, const struct FToolViewInput& Input);

    /** Where the sight line of Input meets the plane of Entity, from the entity and without its turn */
    [[nodiscard]] static TOptional<FVector2> FindPlace(FEntity Entity, const struct FToolViewInput& Input);

    /** The place in the world of Point, which is from Entity and without its turn */
    [[nodiscard]] static FVector ToWorld(FEntity Entity, FVector2 Point);

    /** Takes hold of the place under the mouse; on a side, or on an outline without points, that makes them */
    static void BeginDrag(FOutlineHandlesData& Data, class IEditorContext& Editor, const struct FToolViewInput& Input);

    /** Moves the held point to the mouse */
    static void UpdateDrag(const FOutlineHandlesData& Data, const struct FToolViewInput& Input);

    /** Ends the drag, as one step to undo, or as none for bCancel */
    static void EndDrag(FOutlineHandlesData& Data, class IEditorContext& Editor, bool bCancel);

    /** Takes the selected point out, as one step to undo */
    static void RemoveSelected(FOutlineHandlesData& Data, class IEditorContext& Editor);

    /** The points at Spot of Entity, to change; null when they went away */
    [[nodiscard]] static TArray<FVector2>* EditPoints(FEntity Entity, const FOutlineSpot& Spot);
};

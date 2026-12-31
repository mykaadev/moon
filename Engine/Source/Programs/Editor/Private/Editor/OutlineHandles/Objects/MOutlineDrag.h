#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/OutlineHandles/Types/FOutlineHandlesData.h"
#include "EditorFramework/Panels/Objects/MViewDrag.h"

// Moves a point of an outline, which it makes first when the mouse is on a side
class MOutlineDrag final : public MViewDrag
{
public: // Functions
    /** Takes hold of what is under the mouse in InData */
    MOutlineDrag(FOutlineHandlesData& InData, class IEditorContext& InEditor);

    void Move(const FToolViewInput& Input) override;
    void TakeBack() override;

private: // Variables
    /** The handles, whose selected point moves */
    FOutlineHandlesData& Data;

    /** The editor */
    class IEditorContext& Editor;

    /** The entity whose outline it is */
    FEntity Entity;

    /** What the mouse took hold of */
    FOutlineSpot Taken;

    /** From the mouse to the point; not set before the first move */
    TOptional<FVector2> Grip;

    /** True once the undo step keeps the entity */
    bool bChanged = false;
};

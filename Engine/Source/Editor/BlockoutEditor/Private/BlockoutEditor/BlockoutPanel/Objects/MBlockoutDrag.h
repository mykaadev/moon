#pragma once

#include "BlockoutEditor/BlockoutPanel/Types/FBlockoutPanelData.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Objects/MViewDrag.h"

// Moves the selected parts of a blockout mesh: faces along the way they look, or new ones out of them, and points and edges over the ground
class MBlockoutDrag final : public MViewDrag
{
public: // Functions
    /** Takes hold of the selected parts in InData; with Shift, faces are pulled out with new ones along the sides */
    MBlockoutDrag(FBlockoutPanelData& InData, class IEditorContext& InEditor, const FToolViewInput& Input);

    void Move(const FToolViewInput& Input) override;
    [[nodiscard]] bool Finish() override;

private: // Variables
    /** The panel's data, with the selected parts */
    FBlockoutPanelData& Data;

    /** The editor */
    class IEditorContext& Editor;

    /** The solid before it */
    FBlockoutSolid Before;

    /** Where the mouse took hold of the parts, in the world */
    FVector Start;

    /** The way that faces are pulled, in the world, and the direction in which the mouse says how far */
    FVector Axis;
    FVector PullAxis;

    /** How far they were moved, in the world */
    FVector Offset;

    /** True to put new faces along the sides of what is pulled */
    bool bExtrude = false;

    /** True once the undo step keeps the mesh */
    bool bMoved = false;
};

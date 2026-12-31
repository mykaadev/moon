#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Objects/MViewDrag.h"
#include "SplineEditor/SplinePanel/Types/FSplinePanelData.h"

// Moves a point of a spline over the ground, or up and down with Shift, or sets how wide it is. On the line it makes the point first
class MSplineDrag final : public MViewDrag
{
public: // Functions
    /** Takes hold of the handle under the mouse in InData */
    MSplineDrag(FSplinePanelData& InData, class IEditorContext& InEditor);

    void Move(const FToolViewInput& Input) override;

private: // Functions
    /** Makes the new point, and finds whether the held one lies on the ground */
    void Take(const FToolViewInput& Input);

    /** Makes the held point as wide as the mouse is far from it */
    void SetWidth(const FToolViewInput& Input);

    /** Where the held point goes; unset when the mouse says nothing */
    [[nodiscard]] TOptional<FVector> FindTarget(const FToolViewInput& Input);

private: // Variables
    /** The panel's data, whose selected point moves */
    FSplinePanelData& Data;

    /** The editor */
    class IEditorContext& Editor;

    /** The entity that has the spline */
    FEntity Entity;

    /** What is dragged */
    FSplineSpot Spot;

    /** Where the mouse took hold of it, on the ground or on the flat plane through the point */
    FVector Start;

    /** The sight line that it followed last; it stays put until this moves, whatever the ground does under it */
    FVector RayStart;
    FVector RayDirection;

    /** True when the point lay on the ground, so it stays on it */
    bool bOnGround = false;
};

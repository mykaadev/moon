#pragma once

#include "BlockoutEditor/BlockoutPanel/Types/FBlockoutPanelData.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Types/FToolViewInput.h"

// Draws new shapes in the viewport: first what they cover, then their height
class LBlockoutDraftsLibrary final
{
public: // Functions
    LBlockoutDraftsLibrary() = delete;

    /** Goes on with the shape being drawn. True when the mouse belongs to it */
    [[nodiscard]] static bool HandleInput(FBlockoutPanelData& Data, class IEditorContext& Editor, const FToolViewInput& Input, bool bPressed);

    /** The shape being drawn, around the middle of what it covers, which is OutMiddle in the world */
    [[nodiscard]] static FBlockoutSolid MakeSolid(const FBlockoutPanelData& Data, FVector& OutMiddle);

    /** Where the sight line of Input meets the plane of Ground, on its grid of size Grid; unset when it does not */
    [[nodiscard]] static TOptional<FVector2> FindPlace(const FBlockoutGround& Ground, const FToolViewInput& Input, float Grid);

    /** Place of Ground in the world */
    [[nodiscard]] static FVector ToWorld(const FBlockoutGround& Ground, FVector2 Place);

    /** How far along the line through Point in the direction Axis the sight line of Input is nearest to it; unset when both
     * go the same way */
    [[nodiscard]] static TOptional<float> FindAlong(const FToolViewInput& Input, const FVector& Point, const FVector& Axis);

    /** The direction whose places FindAlong gives for pulling something at Point along Axis: Axis itself, or up on the
     * screen when one looks almost along Axis, such as straight at a wall */
    [[nodiscard]] static FVector GetPullAxis(const FToolViewInput& Input, const FVector& Axis);

    /** Value on a grid of size Grid; as it is with 0 */
    [[nodiscard]] static float Snap(float Value, float Grid);

private: // Functions
    /** The surface under the mouse as a ground to draw on; unset where there is none */
    [[nodiscard]] static TOptional<FBlockoutGround> FindGround(const FToolViewInput& Input);

    /** Starts the second stage, or ends the shape when it covers nothing */
    static void StartHeight(FBlockoutPanelData& Data);
};

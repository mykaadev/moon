#pragma once

#include "CoreMinimal.h"
#include "Rendering/FCameraView.h"
#include "World/Data/FRenderFrame.h"

// Builds a world's render frame: the plain data that rendering reads instead of the world
class FRenderFrames final
{
public: // Functions
    FRenderFrames() = delete;

    /** World as it looks this frame, blended Alpha of the way from the last step to this one, with Debug's shapes when Debug is not null */
    [[nodiscard]] static FRenderFrame Build(class MWorld& World, float Alpha, const class MDebugDraw* Debug);

    /** Lights View with World's active lights: the brightest sun, and every sky light added to its sky. False when World has no active light, and View is left as it was */
    static bool AddLights(class MWorld& World, FSceneView& View);

    /** Gives View the exposure and the tonemapper of Camera */
    static void CopyExposure(const struct FCameraComponent& Camera, FSceneView& View);

    /** The view Frame is seen through, perspective included, on a picture of PictureSize in any unit, such as a painter's points; unset when Frame has no camera */
    [[nodiscard]] static TOptional<FCameraView> GetCameraView(const FRenderFrame& Frame, FVector2 PictureSize);

    /** The view of World's view camera where its last step left it, on a picture of PictureSize; unset without a camera. For code that runs in fixed steps */
    [[nodiscard]] static TOptional<FCameraView> GetCameraView(class MWorld& World, FVector2 PictureSize);

    /** The flat view facing Frame's plane that its sprites are drawn through, on a picture of PictureSize */
    [[nodiscard]] static FCameraView GetPlaneView(const FRenderFrame& Frame, FVector2 PictureSize);

private:
    /** Gives Frame the view camera of World, blended Alpha of the way from its last step; nothing without one */
    static void AddCamera(class MWorld& World, float Alpha, FRenderFrame& Frame);
};

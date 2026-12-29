#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/FCameraView.h"
#include "Rendering/Types/FRenderFrame.h"
#include "World/Sprites/Types/FSpriteOrder.h"
#include "World/Types/FEntity.h"

// Builds a world's render frame: the plain data that rendering reads instead of the world
class LRenderFramesLibrary final
{
public: // Functions
    LRenderFramesLibrary() = delete;

    /** Builds World's frame blended Alpha between steps, with Debug shapes and PostProcesses when set */
    [[nodiscard]] static FRenderFrame Build(class MWorld& World, float Alpha, const class SDebugDrawSubsystem* Debug,
        const class MRenderViewRegistry* Views, const class MPostProcessRegistry* PostProcesses = nullptr);

    /** Adds to View the post processes whose Gather runs for Camera, in their order */
    static void AddPostProcesses(
        class MWorld& World, FEntity Camera, const class MPostProcessRegistry& PostProcesses, FSceneView& View);

    /** Adds to Frame all that Debug shows over World, such as shapes and the reach of lights, placed at Alpha; nothing without Debug */
    static void AddDebugViews(const class SDebugDrawSubsystem* Debug, class MWorld& World, float Alpha, FRenderFrame& Frame);

    /** Finds the fog of Frame's 2D scene, and says how thick it is before each sprite, grid of tiles and effect. Does nothing without fog */
    static void AddFlatFog(struct FRenderFrame& Frame);

    /** Lights View with World's brightest sun and sky light, and gives it the scene values and what the systems of World add, such as the wind;
     * returns the lights found */
    static FFoundLights AddLights(class MWorld& World, FSceneView& View);

    /** Adds World's active point and spot lights to OutLights, placed at Alpha */
    static void AddLocalLights(class MWorld& World, float Alpha, TArray<FRenderLight>& OutLights,
        const TFunction<bool(FEntity)>& IsShown = {});

    /** Adds the lamps inside Mesh to OutLights; none when its EmissiveScale is 0 */
    static void AddMeshLights(
        TArrayView<const struct FMeshLight> Lights, const FRenderMesh& Mesh, TArray<FRenderLight>& OutLights);

    /** The view Frame is seen through on a PictureSize picture; unset without a camera */
    [[nodiscard]] static TOptional<FCameraView> GetCameraView(const FRenderFrame& Frame, FVector2 PictureSize);

    /** The flat view facing Frame's plane that its sprites are drawn through */
    [[nodiscard]] static FCameraView GetPlaneView(const FRenderFrame& Frame, FVector2 PictureSize);

private:
    // A sprite with what orders it among the others
    struct FSortedSprite final
    {
        /** The sprite as it is drawn */
        FRenderSprite Sprite;

        /** Where it lies among them */
        FSpriteOrder Order;
    };

    /** Adds World's visible sprites to OutSprites, blended Alpha from the last step */
    static void AddSprites(
        class MWorld& World, const struct FScenePlane& Plane, float Alpha, TArray<FRenderSprite>& OutSprites);

    /** Makes a light at Position along Direction; Range in centimeters, angles in degrees */
    [[nodiscard]] static FRenderLight MakeLight(const FVector& Position, const FVector& Direction,
        const FLinearColor& Color, float Candela, float Range, float InnerConeAngle, float OuterConeAngle);

    /** Gives Frame the view camera of World, blended Alpha from its last step */
    static void AddCamera(class MWorld& World, float Alpha, FRenderFrame& Frame);
};

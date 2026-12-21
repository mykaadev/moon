#pragma once

#include "CoreMinimal.h"
#include "Rendering/Data/FRenderFrame.h"
#include "Rendering/FCameraView.h"
#include "World/MEntity.h"

// Builds a world's render frame: the plain data that rendering reads instead of the world
class FRenderFrames final
{
public: // Types
    /** The sun and sky lights a world holds */
    struct FFoundLights final
    {
        /** True when the world has an active sun, sky light or sky */
        bool bAny = false;

        /** The suns that shine */
        int32 SunCount = 0;

        /** The active sky lights */
        int32 SkyCount = 0;
    };

public: // Functions
    FRenderFrames() = delete;

    /** Builds World's frame blended Alpha between steps, with Debug shapes and PostProcesses when set */
    [[nodiscard]] static FRenderFrame Build(class MWorld& World, float Alpha, const class MDebugDraw* Debug,
        const class MRenderViews* Views, const class MPostProcesses* PostProcesses = nullptr);

    /** Adds to View the post processes whose Gather runs for Camera, in their order */
    static void AddPostProcesses(
        class MWorld& World, MEntity Camera, const class MPostProcesses& PostProcesses, FSceneView& View);

    /** Adds the debug shapes of World's subsystems and Debug to Frame, placed at Alpha */
    static void AddDebugShapes(const class MDebugDraw& Debug, class MWorld& World, float Alpha, struct FRenderFrame& Frame);

    /** Lights View with World's brightest sun and sky light; returns the lights found */
    static FFoundLights AddLights(class MWorld& World, FSceneView& View);

    /** Adds World's active point and spot lights to OutLights, placed at Alpha */
    static void AddLocalLights(class MWorld& World, float Alpha, TArray<FRenderLight>& OutLights,
        const TFunction<bool(MEntity)>& IsShown = {});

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

        /** Its draw order */
        int32 DrawOrder = 0;

        /** Its entity's number, the last tie-break, the same every frame */
        uint32 Number = 0;
    };

    /** Whether Left draws before Right, by draw order, texture batch, then entity */
    [[nodiscard]] static bool IsDrawnBefore(const FSortedSprite& Left, const FSortedSprite& Right, bool bByHeight);

    /** Adds World's visible sprites to OutSprites, blended Alpha from the last step */
    static void AddSprites(
        class MWorld& World, const struct FScenePlane& Plane, float Alpha, TArray<FRenderSprite>& OutSprites);

    /** Makes a light at Position along Direction; Range in centimeters, angles in degrees */
    [[nodiscard]] static FRenderLight MakeLight(const FVector& Position, const FVector& Direction,
        const FLinearColor& Color, float Candela, float Range, float InnerConeAngle, float OuterConeAngle);

    /** Gives Frame the view camera of World, blended Alpha from its last step */
    static void AddCamera(class MWorld& World, float Alpha, FRenderFrame& Frame);
};

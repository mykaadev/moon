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

    /**
     * World as it looks this frame, blended Alpha of the way from the last step to this one, with Debug's shapes when
     * Debug is not null, in the mode of Views that Debug has on; lit when either is null
     */
    [[nodiscard]] static FRenderFrame Build(
        class MWorld& World, float Alpha, const class MDebugDraw* Debug, const class MRenderViews* Views);

    /**
     * Adds to Frame the shapes World's subsystems add for Debug, placed Alpha of the way from the last step to this
     * one, then Debug's own shapes; a 3D shape makes the frame show its scene
     */
    static void AddDebugShapes(const class MDebugDraw& Debug, class MWorld& World, float Alpha, struct FRenderFrame& Frame);

    /**
     * Lights View, whose eye is set, with World's active lights: the brightest sun and the brightest sky light, with its
     * ground, then what World's subsystems add, such as a sky. Returns the lights found; with none, View is left as it was
     */
    static FFoundLights AddLights(class MWorld& World, FSceneView& View);

    /**
     * Adds World's active point and spot lights to OutLights, placed Alpha of the way from the last step to this one;
     * when IsShown is set, only those of the entities it accepts
     */
    static void AddLocalLights(class MWorld& World, float Alpha, TArray<FRenderLight>& OutLights,
        const TFunction<bool(MEntity)>& IsShown = {});

    /**
     * Adds Lights, the lamps inside the mesh that Mesh draws, to OutLights: placed by its transform, at their own
     * brightness, none when its EmissiveScale is 0
     */
    static void AddMeshLights(
        TArrayView<const struct FMeshLight> Lights, const FRenderMesh& Mesh, TArray<FRenderLight>& OutLights);

    /**
     * The view Frame is seen through, perspective included, on a picture of PictureSize in any unit, such as a
     * canvas's points; unset when Frame has no camera
     */
    [[nodiscard]] static TOptional<FCameraView> GetCameraView(const FRenderFrame& Frame, FVector2 PictureSize);

    /** The flat view facing Frame's plane that its sprites are drawn through, on a picture of PictureSize */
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

    /**
     * Whether Left draws before Right: by draw order; of equal ones, higher first when bByHeight, then those sharing a
     * texture together so they draw in one batch, then by entity
     */
    [[nodiscard]] static bool IsDrawnBefore(const FSortedSprite& Left, const FSortedSprite& Right, bool bByHeight);

    /** Adds World's visible sprites to OutSprites, blended Alpha of the way from the last step, in drawing order */
    static void AddSprites(
        class MWorld& World, const struct FScenePlane& Plane, float Alpha, TArray<FRenderSprite>& OutSprites);

    /**
     * A light at Position shining along Direction, of Candela times Color, reaching Range centimeters or without one
     * where it falls to 1 lux, with cone angles in degrees from its axis: a spot's at most 90, 180 for a point light
     */
    [[nodiscard]] static FRenderLight MakeLight(const FVector& Position, const FVector& Direction,
        const FLinearColor& Color, float Candela, float Range, float InnerConeAngle, float OuterConeAngle);

    /** Gives Frame the view camera of World, blended Alpha of the way from its last step; nothing without one */
    static void AddCamera(class MWorld& World, float Alpha, FRenderFrame& Frame);
};

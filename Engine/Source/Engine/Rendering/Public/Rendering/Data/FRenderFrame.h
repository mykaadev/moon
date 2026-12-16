#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"
#include "Math/FTransform.h"
#include "Rendering/RenderingTypes.h"
#include "World/FScenePlane.h"

// One sprite to draw, on the scene's plane, as it is this frame
struct FRenderSprite final
{
    /** The texture */
    FAssetId Texture{};

    /** The middle of the sprite, in centimeters on the 2D plane */
    FVector2 Center{};

    /** The size, in centimeters, with the entity's scale */
    FVector2 Size{};

    /** The facing, in radians counterclockwise from the screen's right */
    float Angle = 0.0f;

    /** The tint */
    FColor Tint = FColor::White();

    /** The part of the texture it shows, in pixels; a zero size for the whole texture */
    FVector2 RegionPosition{};
    FVector2 RegionSize{};
};

// The camera a frame is seen through
struct FRenderCamera final
{
    /** False when the world has no active camera, so the renderer's camera stays as it is */
    bool bValid = false;

    /** The point in the middle of the view, on the 2D plane */
    FVector2 Center;

    /** How many centimeters the shorter side of the view shows */
    float ViewSize = 1000.0f;
};

// What a world looks like in one frame, as plain data: the camera, the sprites in the order
// they are drawn, and the debug shapes. The game builds it from the world; rendering reads only
// this, never the world, so rendering can move to a thread of its own
struct FRenderFrame final
{
    /** The scene's plane, which the debug shapes are drawn on */
    FScenePlane Plane;

    /** The camera */
    FRenderCamera Camera;

    /** How the 3D part is seen and lit: the camera's eye, lens and exposure, the sun and the sky */
    FSceneView Scene;

    /** How far the frame is between the last step and the next, from 0 to 1, which places what moves */
    float Alpha = 1.0f;

    /** The point and spot lights of active entities; the lights inside meshes are added as the meshes draw */
    TArray<FRenderLight> Lights;

    /** The visible sprites, lowest draw order first */
    TArray<FRenderSprite> Sprites;

    /** The debug shapes: the colliders whose categories are on, then the step's shapes */
    TArray<FDebugShape> DebugShapes;

    /** What a tool outlines over the scene; empty in games */
    FRenderOutline Outline;

    /** The grid a tool draws over the scene; unset in games */
    TOptional<FRenderGrid> Grid;

    /**
     * True when the frame draws a 3D scene: its world has meshes, or it has 3D debug shapes, or a camera with
     * perspective
     */
    bool bScene = false;

    /** True when more than one directional light shines, of which only the brightest lights the scene */
    bool bSeveralSuns = false;

    /** True when more than one sky light is active, of which only the brightest lights the scene */
    bool bSeveralSkies = false;

    /** True when the reach of each point and spot light is drawn over the scene */
    bool bLightRanges = false;

    /** True when the boxes around mesh parts are drawn over the scene */
    bool bPartBoxes = false;

    /**
     * False when no point or spot light lights the scene, the lamps inside meshes included, as in a view without
     * lighting
     */
    bool bLocalLights = true;
};

#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FTransform.h"
#include "Rendering/Types/RenderingTypes.h"
#include "World/Debug/Types/DebugTypes.h"
#include "World/Types/FScenePlane.h"

// One sprite to draw, on the scene's plane, as it is this frame
struct FRenderSprite final
{
    /** The texture */
    FAssetId Texture;

    /** The middle of the sprite, in centimeters on the 2D plane */
    FVector2 Center;

    /** The size, in centimeters, with the entity's scale */
    FVector2 Size;

    /** Its place from the back to the front */
    int32 DrawOrder = 0;

    /** The facing, in radians counterclockwise from the screen's right */
    float Angle = 0.0f;

    /** The tint */
    FColor Tint = FColor::White();

    /** The part of the texture it shows, in pixels; a zero size for the whole texture */
    FVector2 RegionPosition;
    FVector2 RegionSize;

    /** False for one that the lights of the scene do not light */
    bool bLit = true;

    /** How it is bent, in place of its center, size and angle; null for a flat one */
    TSharedPtr<const struct FSpritePose> Pose;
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

// What a world looks like in one frame, as plain data; rendering reads only this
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

    /** The point and spot lights of active entities */
    TArray<FRenderLight> Lights;

    /** The visible sprites, lowest draw order first */
    TArray<FRenderSprite> Sprites;

    /** The debug shapes: the colliders whose categories are on, then the step's shapes */
    TArray<FDebugShape> DebugShapes;

    /** What a tool outlines over the scene; empty in games */
    FRenderOutline Outline;

    /** The grid a tool draws over the scene; unset in games */
    TOptional<FRenderGrid> Grid;

    /** True when the frame draws a 3D scene: meshes, 3D debug shapes, or a perspective camera */
    bool bScene = false;

    /** The post processes of a 2D scene, which run over its sprites too. Those of a 3D scene are in Scene */
    TArray<FPostProcessRun> FlatPostProcesses;

    /** True when effects lie among the sprites of a 2D scene; false when they are in the 3D scene */
    bool bFlatEffects = false;

    /** True when the scene has a sun or a sky, whose light falls alike on all sprites of a 2D scene */
    bool bEvenLight = false;

    /** True when more than one directional light shines, of which only the brightest lights the scene */
    bool bSeveralSuns = false;

    /** True when more than one sky light is active, of which only the brightest lights the scene */
    bool bSeveralSkies = false;

    /** True when the reach of each point and spot light is drawn over the scene */
    bool bLightRanges = false;

    /** True when the boxes around mesh parts are drawn over the scene */
    bool bPartBoxes = false;

    /** What is drawn of the wind over the ground */
    FRenderWindView WindView;

    /** False when no point or spot light lights the scene, lamps in meshes included */
    bool bLocalLights = true;
};

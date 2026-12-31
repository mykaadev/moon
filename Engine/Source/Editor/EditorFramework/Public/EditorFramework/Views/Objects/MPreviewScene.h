#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/Views/Objects/MEditorViewCamera.h"
#include "EditorFramework/Views/Objects/MWorldPainter.h"

// A model on its own in a small 3D view, for the windows of tools. The left button turns the view, the right one moves it, the wheel comes nearer and F fits the model again.
// Draw it in the panel, and call Render from the Render of the window
class MPreviewScene final
{
public: // Functions
    /** A view without a model yet, with the assets of InApplication */
    explicit MPreviewScene(class MApplication& InApplication);

    /** Releases the picture and what draws it */
    ~MPreviewScene();

    MPreviewScene(const MPreviewScene&) = delete;
    MPreviewScene& operator=(const MPreviewScene&) = delete;

    /** Shows the model Mesh in Material, or in its own materials without one. The same ones again change nothing */
    void ShowMesh(FAssetId Mesh, FAssetId Material = {});

    /** Puts the bones of the model where Pose has them; null for how the file holds it */
    void SetPose(const TSharedPtr<const struct FMeshPose>& Pose);

    /** The world that it shows, for a tool that puts its own things there. ShowMesh makes a new one */
    [[nodiscard]] class MWorld& GetWorld() const { return *World; }

    /** Looks at the box from Min to Max, now and when F fits the view again */
    void ShowBox(const FVector& Min, const FVector& Max);

    /** Puts the lines of the ground at Height, in centimeters; 0 at first */
    void SetGroundHeight(float Height) { GroundHeight = Height; }

    /** Draws lines between the bones over the model, or not */
    void ShowBones(bool bShow) { bBones = bShow; }

    /** Draws the view on all of Canvas, and moves it with the mouse */
    void Draw(const class WUICanvasWidget& Canvas);

    /** Draws the picture that Draw shows, when it was drawn since the last time */
    void Render(class MRenderer& Renderer);

private: // Functions
    /** Turns, moves and zooms the view with the mouse */
    void HandleMouse(const WUICanvasWidget& Canvas);

    /** Fits the model into the view once it is read, and with bAgain also when it was fitted before */
    void Fit(bool bAgain);

    /** Gives the models of the world the pose */
    void PutPose();

    /** The lines between the bones, where the model shows them now */
    [[nodiscard]] TArray<struct FDebugShape> MakeBones() const;

private: // Variables
    /** Has the assets */
    MApplication& Application;

    /** A world with only the model */
    TUniquePtr<class MWorld> World;

    /** The camera */
    MEditorViewCamera View;

    /** The model, how it is dressed and the pose that it is in */
    FAssetId Shown;
    FAssetId Dress;
    TSharedPtr<const FMeshPose> Pose;

    /** The size of the picture in pixels, and how many of them a point of the UI has */
    FVector2 PictureSize;
    float Density = 1.0f;

    /** The size of the model that the view was fitted to; zero before it was read */
    FVector FittedSize;

    /** The box that ShowBox gave, and whether the view still has to fit it */
    FVector BoxMin;
    FVector BoxMax;
    bool bHasBox = false;
    bool bFitsBox = false;

    /** The color of the lines between the bones, and of the ground, as the panel had it */
    FColor BoneColor;
    FColor GridColor;

    /** How high the lines of the ground are */
    float GroundHeight = 0.0f;

    /** True while the lines between the bones show */
    bool bBones = false;

    /** True when it was drawn since the last picture */
    bool bDrawn = false;

    /** Draws the world into the picture */
    MWorldPainter Painter;

    /** The picture */
    TUniquePtr<class ATextureAsset> Picture;
};

#pragma once

#include "CoreMinimal.h"
#include "Rendering/FCameraView.h"
#include "Rendering/RenderingTypes.h"

// Draws each frame. Two coordinate spaces:
//   screen  pixels, origin at the top-left corner, Y pointing down: the HUD and menus
//   world   centimeters, Y pointing up, seen through the camera: the game world
//
//     Renderer.SetCamera(Camera);
//     Renderer.DrawSprite(*ShipTexture, ShipPosition, {120.0f, 120.0f}, ShipAngle);
//     Renderer.DrawText(*HudFont, "Ore 12", {16.0f, 16.0f}, FColor::White());
//
// Rotations are in radians, counterclockwise as seen on the screen
class MRenderer final
{
public: // Functions
    /** Destroys the platform renderer */
    ~MRenderer();

    MRenderer(const MRenderer&) = delete;
    MRenderer& operator=(const MRenderer&) = delete;

    /** Loads a PNG image into a texture. Game code loads textures through the asset manager */
    [[nodiscard]] TResult<TUniquePtr<class MTexture>> LoadTexture(FStringView FilePath);

    /** A texture of Image, which may have been decoded on another thread. Name names it in error messages. Main thread only */
    [[nodiscard]] TResult<TUniquePtr<class MTexture>> CreateTexture(const struct FImage& Image, FStringView Name);

    /** Creates a texture that drawing can go into, Size pixels large, such as the picture of an editor's viewport */
    [[nodiscard]] TResult<TUniquePtr<class MTexture>> CreateRenderTarget(FVector2 Size);

    /** Draws into Target, or into the window again when it is null. Positions and the output size are then the target's */
    void SetRenderTarget(class MTexture* Target);

    /** Fills the whole of what is drawn into now, the window or a render target, with Color */
    void Clear(FColor Color);

    /** Renders a TrueType font at PixelHeight. Game code loads fonts through the asset manager */
    [[nodiscard]] TResult<TUniquePtr<class MFont>> LoadFont(FStringView FilePath, float PixelHeight);

    /** Sets the color that each frame starts with */
    void SetClearColor(FColor Color);

    /** The color that each frame starts with */
    [[nodiscard]] FColor GetClearColor() const { return ClearColor; }

    /** Sets the camera that world-space drawing uses */
    void SetCamera(const FCameraView& InCamera);

    /** The camera that world-space drawing uses */
    [[nodiscard]] const FCameraView& GetCamera() const { return Camera; }

    /** The drawable area in pixels: the game's part of the window, which the tool panels may make smaller. Changes when the window is resized */
    [[nodiscard]] FVector2 GetOutputSize() const;

    /** Fills a rectangle in screen space. Position is its top-left corner */
    void FillRect(FVector2 Position, FVector2 Size, FColor Color);

    /** Draws a texture in screen space. Position is its top-left corner; it turns around its center; Tint multiplies its colors */
    void DrawTexture(const class MTexture& Texture, FVector2 Position, FVector2 Size, float RotationRadians = 0.0f, FColor Tint = FColor::White());

    /** Draws text in screen space. Position is the top-left corner of the first line */
    void DrawText(const class MFont& Font, FStringView Text, FVector2 Position, FColor Color);

    /** The width and height that DrawText would cover, in pixels */
    [[nodiscard]] FVector2 MeasureText(const class MFont& Font, FStringView Text) const;

    /** Draws a texture in world space, centered on Center, WorldSize centimeters large; Tint multiplies its colors. A region size above zero draws only the part of the texture at RegionPosition, in pixels */
    void DrawSprite(const class MTexture& Texture, FVector2 Center, FVector2 WorldSize, float RotationRadians = 0.0f, FColor Tint = FColor::White(), FVector2 RegionPosition = {}, FVector2 RegionSize = {});

    /** Draws the outline of a circle in world space */
    void DrawWorldCircle(FVector2 Center, float Radius, FColor Color);

    /** Draws a line in world space, one pixel wide */
    void DrawWorldLine(FVector2 From, FVector2 To, FColor Color);

    /** Draws triangles in screen space: each three Indices name the corners of one, among Vertices. With a Texture, each vertex's TextureCoordinate (0 to 1) picks the point of it, and its Color multiplies it */
    void DrawTriangles(const class MTexture* Texture, TArrayView<const struct FRenderVertex> Vertices, TArrayView<const int32> Indices);

    /** Draws a line in screen space, Thickness pixels wide */
    void DrawLine(FVector2 From, FVector2 To, FColor Color, float Thickness = 1.0f);

private:
    // The application creates the renderer, drives its frames and draws ImGui with it
    friend class MApplication;

    /** Turns waiting for the display between frames on or off. The application calls it when r.VSync changes */
    void SetVSync(bool bEnabled);

    /** Draws the game into the part of the window at Position, Size pixels large, until ResetViewport. Positions are then relative to its top-left corner */
    void SetViewport(FVector2 Position, FVector2 Size);

    /** Draws into the whole window again */
    void ResetViewport();

    /** Creates the platform renderer for Window */
    [[nodiscard]] static TResult<TUniquePtr<MRenderer>> Create(struct SDL_Window& Window, bool bVSync);

    /** Constructor */
    explicit MRenderer(struct SDL_Renderer& InSdlRenderer);

    /** Clears the frame to the clear color */
    void BeginFrame();

    /** Shows the frame */
    void EndFrame();

    /** Saves what was drawn so far in this frame as a PNG image */
    TResult<void> SaveScreenshot(FStringView FilePath);

    /** Draws the part of Texture at SourcePosition and SourceSize into the screen rectangle at TargetPosition and TargetSize */
    void DrawTexturePart(const class MTexture& Texture, FVector2 SourcePosition, FVector2 SourceSize, FVector2 TargetPosition, FVector2 TargetSize, FColor Tint, float RotationRadians);

private: // Variables
    /** The platform renderer. The renderer owns and destroys it */
    struct SDL_Renderer* SdlRenderer = nullptr;

    /** The color that each frame starts with */
    FColor ClearColor = FColor::Black();

    /** The camera that world-space drawing uses */
    FCameraView Camera;
};

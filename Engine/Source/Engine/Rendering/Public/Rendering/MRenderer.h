#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Rendering/FCameraView.h"
#include "Rendering/RenderingTypes.h"

// Draws each frame. Two coordinate spaces:
//   screen  pixels, origin at the top-left corner, Y pointing down
//   world   centimeters, Y pointing up, seen through the camera: the game world
//
//     Renderer.SetCamera(Camera);
//     Renderer.DrawSprite(*ShipTexture, ShipPosition, {120.0f, 120.0f}, ShipAngle);
//
// Rotations are in radians, counterclockwise as seen on the screen
class MRenderer final
{
public: // Functions
    /** The platform window flags the renderer needs, for the window it draws into */
    [[nodiscard]] static uint64 GetWindowFlags();

    /**
     * Starts the GPU for Window, which must outlive the renderer. Validation checks every GPU call when the checking
     * layer is installed
     */
    [[nodiscard]] static TResult<TUniquePtr<MRenderer>> Create(
        const class MWindow& Window, bool bVSync, bool bValidation);

    /** Waits for the GPU, then releases it */
    ~MRenderer();

    MRenderer(const MRenderer&) = delete;
    MRenderer& operator=(const MRenderer&) = delete;

    /** Turns waiting for the display between frames on or off. The application calls it when r.VSync changes */
    void SetVSync(bool bEnabled);

    /** Turns keeping the farthest shadow cascade over frames on or off; off draws it fresh every frame */
    void SetShadowCache(bool bEnabled);

    /** Turns occlusion culling on or off: with it, the camera skips meshes hidden behind what it saw last frame */
    void SetOcclusionCulling(bool bEnabled);

    /**
     * Sets how many pixels a simpler level of detail may stray from the full mesh on screen before the full one draws;
     * 0 draws only full meshes
     */
    void SetLodError(float Pixels);

    /**
     * Draws the game into the part of the window at Position, Size pixels large, until ResetViewport. Positions are
     * then relative to its top-left corner
     */
    void SetViewport(FVector2 Position, FVector2 Size);

    /** Draws into the whole window again */
    void ResetViewport();

    /**
     * Starts a frame: clears it to the clear color. DeltaTime is the seconds since the last frame, which the scene's
     * moving effects step by
     */
    void BeginFrame(float DeltaTime);

    /** Draws UI over the frame; it must stay valid until the frame ends */
    void RenderUI(struct ImDrawData* UI);

    /** Sends the frame to the GPU and shows it */
    void EndFrame();

    /** The frame, with its UI, as an image. Waits for the GPU */
    [[nodiscard]] TResult<struct FImage> CaptureFrame();

    /** Starts drawing the UI on the GPU */
    TResult<void> StartUI();

    /** Stops drawing the UI on the GPU */
    void StopUI();

    /** Starts a UI frame */
    void NewUIFrame();

    /**
     * A texture of Image with all its sizes, RGBA8 or in blocks, which may have been decoded on another thread; an sRGB
     * image is read in linear light. Name names it in error messages and in the textures view. Main thread only
     */
    [[nodiscard]] TResult<TUniquePtr<class MTexture>> CreateTexture(const struct FImage& Image, FStringView Name);

    /** The textures made from images that are still loaded, largest first */
    [[nodiscard]] TArray<FResidentTexture> GetResidentTextures() const;

    /**
     * A mesh of Data, its materials reading Images by index and image assets through FindAssetTexture, given an id and
     * true for display-encoded color; Data and Images may have been read on another thread. An asset with no texture
     * reads white. Name names it in error messages. Main thread only
     */
    [[nodiscard]] TResult<TUniquePtr<class MStaticMesh>> CreateMesh(const struct FMeshData& Data,
        TArrayView<const struct FImage> Images,
        const TFunction<TSharedPtr<class MTexture>(FAssetId, bool)>& FindAssetTexture, FStringView Name);

    /**
     * Starts a 3D scene in what is drawn into now, seen and lit as View says, drawing the kept meshes of the instance
     * scene InstanceScene. Lights drawn after it go into it; it is drawn under the 2D drawing of the same target, its
     * shapes on top over it, and ends with it. A scene with no meshes leaves the target's background and only draws its
     * shapes
     */
    void StartScene(const struct FSceneView& View, int32 InstanceScene);

    /**
     * A new instance scene: meshes the renderer keeps from frame to frame, each in a numbered slot, so only what
     * changes is sent again. Returns its number, for StartScene
     */
    [[nodiscard]] int32 CreateInstanceScene();

    /** Lets go of the instance scene Scene and of its meshes, once this frame is drawn */
    void ReleaseInstanceScene(int32 Scene);

    /**
     * Puts Mesh, placed and looking as Instance says, into Instance's slot of the instance scene Scene, in place of
     * what was there. Mesh is the loaded mesh that Instance's asset names; the asset is not read
     */
    void SetInstance(int32 Scene, const TSharedPtr<const class MStaticMesh>& Mesh, const struct FRenderMesh& Instance);

    /** Empties the slot Slot of the instance scene Scene; an empty slot stays empty */
    void RemoveInstance(int32 Scene, int32 Slot);

    /**
     * Empties every slot of the instance scene Scene, in place: the GPU's copy is sent the emptied slots like any
     * change
     */
    void ResetInstances(int32 Scene);

    /**
     * World to clip space for View over a viewport of ViewportSize pixels, relative to its eye, as a scene started with
     * it draws
     */
    [[nodiscard]] static FMatrix44 GetViewProjection(const struct FSceneView& View, FVector2 ViewportSize);

    /**
     * The width and height that View shows at Depth in front of its eye, over a viewport of ViewportSize pixels: with
     * perspective they grow with depth, without they are the same at every depth
     */
    [[nodiscard]] static FVector2 GetShownSize(const struct FSceneView& View, FVector2 ViewportSize, float Depth);

    /** Lights the scene with Light. Of the lights that reach into the view, the 32 nearest the eye are drawn */
    void DrawLight(const struct FRenderLight& Light);

    /**
     * Reads the current scene's light at Pixel, from the top-left corner of what is drawn into, once the GPU has drawn
     * it; GetLightProbe has it a frame or two later. Returns the number the reading carries, or 0 without a scene
     */
    uint32 RequestLightProbe(FVector2 Pixel);

    /**
     * The light last read back from the scene drawn into Target, or into the window when Target is null; unset before
     * the first
     */
    [[nodiscard]] TOptional<FLightProbe> GetLightProbe(const class MTexture* Target = nullptr) const;

    /**
     * Where Point, in the world, shows in the current scene, in pixels from the top-left corner of what is drawn into;
     * unset behind the eye or without a scene
     */
    [[nodiscard]] TOptional<FVector2> ProjectToScreen(const FVector& Point) const;

    /**
     * A line between two points of the world in the 3D scene started last, Thickness pixels wide; with DepthTest Tested
     * it hides behind the scene's surfaces
     */
    void DrawLine3D(const FVector& From, const FVector& To, FColor Color, float Thickness = 1.0f,
        EDepthTest DepthTest = EDepthTest::Tested);

    /**
     * A square of Size pixels at At in the 3D scene started last; with DepthTest Tested it hides behind the scene's
     * surfaces
     */
    void DrawPoint3D(const FVector& At, FColor Color, float Size = 6.0f, EDepthTest DepthTest = EDepthTest::Tested);

    /**
     * Texture on a square of Size pixels at At in the 3D scene started last, tinted by Tint, the same size at any
     * distance; with DepthTest Tested it hides behind the scene's surfaces
     */
    void DrawPoint3D(const class MTexture& Texture, const FVector& At, float Size, FColor Tint = FColor::White(),
        EDepthTest DepthTest = EDepthTest::Tested);

    /** True when a 3D scene was started in what is drawn into now, so 3D lines and points can be drawn */
    [[nodiscard]] bool HasScene() const;

    /**
     * Texture on a square Size centimeters across, centered on Center in the 3D scene started last and facing the eye,
     * tinted by Tint; with DepthTest Tested it hides behind the scene's surfaces
     */
    void DrawBillboard(const class MTexture& Texture, const FVector& Center, float Size, FColor Tint = FColor::White(),
        EDepthTest DepthTest = EDepthTest::Tested);

    /** Creates a texture that drawing can go into, Size pixels large, such as the picture of an editor's viewport */
    [[nodiscard]] TResult<TUniquePtr<class MTexture>> CreateRenderTarget(FVector2 Size);

    /**
     * Draws into Target, or into the window again when it is null. Positions and the output size are then the target's
     */
    void SetRenderTarget(class MTexture* Target);

    /** Fills the whole of what is drawn into now, the window or a render target, with Color */
    void Clear(FColor Color);

    /** Sets the color that each frame starts with */
    void SetClearColor(FColor Color);

    /** The color that each frame starts with */
    [[nodiscard]] FColor GetClearColor() const { return ClearColor; }

    /** Sets the camera that world-space drawing uses */
    void SetCamera(const FCameraView& InCamera);

    /** The camera that world-space drawing uses */
    [[nodiscard]] const FCameraView& GetCamera() const { return Camera; }

    /**
     * The drawable area in pixels: the game's part of the window, which the tool panels may make smaller. Changes when
     * the window is resized
     */
    [[nodiscard]] FVector2 GetOutputSize() const;

    /** Fills a rectangle in screen space. Position is its top-left corner */
    void FillRect(FVector2 Position, FVector2 Size, FColor Color);

    /**
     * Draws a texture in screen space. Position is its top-left corner; it turns around its center; Tint multiplies its
     * colors
     */
    void DrawTexture(const class MTexture& Texture, FVector2 Position, FVector2 Size, float RotationRadians = 0.0f,
        FColor Tint = FColor::White());

    /**
     * Draws a texture in world space, centered on Center, WorldSize centimeters large; Tint multiplies its colors. A
     * region size above zero draws only the part of the texture at RegionPosition, in pixels
     */
    void DrawSprite(const class MTexture& Texture, FVector2 Center, FVector2 WorldSize, float RotationRadians = 0.0f,
        FColor Tint = FColor::White(), FVector2 RegionPosition = {}, FVector2 RegionSize = {});

    /** Draws the outline of a circle in world space */
    void DrawWorldCircle(FVector2 Center, float Radius, FColor Color);

    /** Draws a line in world space, one pixel wide */
    void DrawWorldLine(FVector2 From, FVector2 To, FColor Color);

    /**
     * Draws triangles in screen space: each three Indices name the corners of one, among Vertices. With a Texture, each
     * vertex's TextureCoordinate (0 to 1) picks the point of it, and its Color multiplies it
     */
    void DrawTriangles(const class MTexture* Texture, TArrayView<const struct FRenderVertex> Vertices,
        TArrayView<const int32> Indices);

    /** Draws a line in screen space, Thickness pixels wide */
    void DrawLine(FVector2 From, FVector2 To, FColor Color, float Thickness = 1.0f);

    /**
     * How the 2D drawing that follows shows: in Complexity each layer adds its step of the ramp, so overlapping sprites
     * grow brighter; in Draws each GPU draw has a color of its own; any other mode draws as usual. Each frame starts
     * lit
     */
    void SetViewMode(ESceneViewMode Mode);

private:
    /** A renderer that draws into InWindow */
    explicit MRenderer(const class MWindow& InWindow);

    /**
     * Draws the part of Texture at SourcePosition and SourceSize into the screen rectangle at TargetPosition and
     * TargetSize
     */
    void DrawTexturePart(const class MTexture& Texture, FVector2 SourcePosition, FVector2 SourceSize,
        FVector2 TargetPosition, FVector2 TargetSize, FColor Tint, float RotationRadians);

    /** A texture per image of Images, kept by Mesh; the texture numbers by image, 0 for an image that has none */
    TArray<uint32> CreateImageTextures(
        TArrayView<const struct FImage> Images, FStringView Name, class MStaticMesh& Mesh);

    /**
     * The levels of detail of Data that are drawn, in order, at most as many as a mesh holds and ending before the first
     * with no measured error; fills the error of each into Mesh
     */
    static TArray<int32> GetDrawnLevels(const struct FMeshData& Data, FStringView Name, class MStaticMesh& Mesh);

    /**
     * Adds to Mesh a section per drawn section of Data, on the levels Levels; returns their materials, one slot per
     * section and its layers after it
     */
    static TArray<struct FGpuMaterial> AddSections(const struct FMeshData& Data, const TArray<int32>& Levels,
        TArrayView<const uint32> ImageTextures,
        const TFunction<TSharedPtr<class MTexture>(FAssetId, bool)>& FindAssetTexture, class MStaticMesh& Mesh);

    /**
     * Adds Material and then its layers to Materials, reading images through ImageTextures and image assets through
     * FindAssetTexture, which Mesh keeps; returns the material's slot
     */
    static uint32 AddMaterial(const struct FMeshMaterial& Material, TArrayView<const uint32> ImageTextures,
        const TFunction<TSharedPtr<class MTexture>(FAssetId, bool)>& FindAssetTexture, class MStaticMesh& Mesh,
        TArray<struct FGpuMaterial>& Materials);

    /** The scene started last in what is drawn into now, or null */
    [[nodiscard]] struct FDrawScene* FindScene() const;

    /** The instance scene numbered Scene, which must exist */
    [[nodiscard]] class MInstanceScene& GetInstanceScene(int32 Scene) const;

    /** Draws a quad with the corners Corners, the texture points Coordinates and the texture Texture */
    void AddQuad(const FVector2 (&Corners)[4], const FVector2 (&Coordinates)[4], FColor Color, uint32 Texture);

    /**
     * Adds a shape of Kind to the scene started last, placed at From and To, with Texture, Color, Size and DepthTest;
     * nothing without a scene
     */
    void AddShape(EShapeKind Kind, uint32 Texture, const FVector& From, const FVector& To, FColor Color, float Size,
        EDepthTest DepthTest);

    /** The batch that the next indices join */
    struct FDrawBatch& GetBatch();

    /** The color a vertex of Color in Batch gets in the view mode of the 2D drawing */
    [[nodiscard]] FColor GetViewColor(FColor Color, const struct FDrawBatch& Batch) const;

    /** Starts drawing into the current target; Clear fills it first */
    void OpenPass(TOptional<FColor> Clear);

    /** The part of the current target drawn into, in pixels */
    void GetViewport(FVector2& OutPosition, FVector2& OutSize) const;

    /** Sends the frame to the GPU; with bReadBack it can be read back after */
    void Submit(bool bReadBack);

private: // Variables
    /** The window it draws into */
    const class MWindow& Window;

    /** The GPU */
    TUniquePtr<class MVulkanDevice> Device;

    /** The window's images, or null when nothing is shown, as in tests */
    TUniquePtr<class MVulkanSwapchain> Swapchain;

    /** The frames in flight */
    TUniquePtr<class MVulkanFrames> Frames;

    /** What the frame draws */
    TUniquePtr<struct FDrawList> DrawList;

    /** The instance scenes, by number; null for a released one */
    TArray<TUniquePtr<class MInstanceScene>> InstanceScenes;

    /** The instance scenes released this frame, kept until it is drawn */
    TArray<TUniquePtr<class MInstanceScene>> ReleasedScenes;

    /** The number the next instance scene is given; no two scenes share one */
    uint64 NextSceneSerial = 1;

    /** Plain white, for shapes */
    TUniquePtr<class MTexture> White;

    /** The render target drawn into, or null for the frame */
    class MTexture* Target = nullptr;

    /** The game's part of the window, while set */
    TOptional<FVector2> ViewportPosition;
    FVector2 ViewportSize;

    /** The UI drawn over the frame, or null */
    struct ImDrawData* UI = nullptr;

    /** True once the frame was sent to the GPU */
    bool bSubmitted = false;

    /** True when the farthest shadow cascade may be kept over frames */
    bool bShadowCache = true;

    /** True when the camera skips meshes hidden behind others */
    bool bOcclusionCulling = true;

    /** The most pixels a simpler level of detail may stray from the full mesh on screen */
    float LodError = 1.0f;

    /** The color that each frame starts with */
    FColor ClearColor = FColor::Black();

    /** How the 2D drawing shows */
    ESceneViewMode ViewMode = ESceneViewMode::Lit;

    /** The camera that world-space drawing uses */
    FCameraView Camera;

    /** Compiles changed shaders while the program runs; null in Shipping */
    TUniquePtr<class MShaderReloader> ShaderReloader;

    /** The meshes drawn in the last frame */
    int32 MeshDraws = 0;

    /** The 3D lines, points and billboards drawn in the last frame */
    int32 ShapeDraws = 0;

    /** The 3D scenes of the last frame with nothing to light, which skipped the light chain */
    int32 EmptyScenes = 0;

    /** The meshes drawn in the last frame with cut-out materials */
    int32 MaskedDraws = 0;

    /** The point and spot lights drawn in the last frame */
    int32 VisibleLights = 0;

    /** The point and spot lights left out in the last frame because their view had too many */
    int32 DroppedLights = 0;

    /** The light probes asked for so far; the last one's number */
    uint32 ProbeRequests = 0;

    /** The seconds since the last frame */
    float FrameSeconds = 0.0f;
};

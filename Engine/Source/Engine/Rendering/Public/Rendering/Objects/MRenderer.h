#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/FCameraView.h"
#include "Rendering/Types/FFlatLook.h"
#include "Rendering/Types/RenderingTypes.h"

// Draws each frame; screen is in pixels with Y down, world in centimeters with Y up
class MRenderer final
{
public: // Functions
    /** Starts the GPU as Desc says for Window, and follows Settings and the detail rules in Rules; all three must outlive the renderer */
    [[nodiscard]] static TResult<TUniquePtr<MRenderer>> Create(const class MWindow& Window, class MSettingRegistry& Settings,
        const class MDetailRulesRegistry& Rules, const struct FRendererDesc& Desc);

    /** Waits for the GPU, then releases it */
    ~MRenderer();

    MRenderer(const MRenderer&) = delete;
    MRenderer& operator=(const MRenderer&) = delete;

    /** Makes the pipelines of every pass in PostProcesses, whose index each run names; call once, after Create */
    TResult<void> AddPostProcesses(const class MPostProcessRegistry& PostProcesses);

    /** True when frames wait for the display, as r.VSync asks */
    [[nodiscard]] bool IsVSync() const;

    /** True once the GPU took a frame no more, as when its driver ended. The program can only end then */
    [[nodiscard]] bool HasStopped() const;

    /** Waits for the GPU and keeps the pipelines made so far, as the program may be ended while it is away */
    void PrepareAway();

    /** Drops the surface of the window, as a phone does; the next frame makes it again. For tests */
    void DropSurface();

    /** Draws the game into the part of the window at Position, Size pixels, until ResetViewport */
    void SetViewport(FVector2 Position, FVector2 Size);

    /** Draws into the whole window again */
    void ResetViewport();

    /** Starts a frame and clears it; DeltaTime is the seconds since the last frame */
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

    /** True while the next frame can take more textures and meshes without being held up; what may wait asks first */
    [[nodiscard]] bool HasUploadRoom() const;

    /** A texture of Image with all its sizes; main thread only */
    [[nodiscard]] TResult<TUniquePtr<class ATextureAsset>> CreateTexture(const struct FImage& Image, FStringView Name);

    /** A texture of Image, RGBA8 pixels of one size, that ChangeTexture may change; bSrgb reads its colors as sRGB, and
     * bSmallerSizes makes its smaller sizes on the GPU. Waits for the GPU only when very much waits to be
     * copied; main thread only */
    [[nodiscard]] TResult<TUniquePtr<class ATextureAsset>> CreateChangingTexture(
        const struct FImage& Image, bool bSrgb, bool bSmallerSizes, FStringView Name);

    /** Shows Areas of Image, as large as Texture, in it from the next frame that is sent on */
    TResult<void> ChangeTexture(
        class ATextureAsset& Texture, const struct FImage& Image, TArrayView<const struct FImageArea> Areas);

    /** The textures made from images that are still loaded, largest first */
    [[nodiscard]] TArray<FResidentTexture> GetResidentTextures() const;

    /** A mesh of Data with its materials reading Images; main thread only. Meshes with the same triangles share them in
     * GPU memory when they come with the same Shape, the number that MAssetLoader::GetShape gives */
    [[nodiscard]] TResult<TUniquePtr<class AStaticMeshAsset>> CreateMesh(const struct FMeshData& Data,
        TArrayView<const struct FImage> Images, const FFindAssetTexture& FindAssetTexture, FStringView Name,
        uint64 Shape = 0);

    /** Material on its own, to draw any mesh with, that looks as Graph says when it has a shader. Main thread only */
    [[nodiscard]] TResult<TUniquePtr<class AMaterialAsset>> CreateMaterial(
        const struct FMeshMaterial& Material, const struct FMaterialGraphUse& Graph, const FFindAssetTexture& FindAssetTexture);

    /** What makes the shaders of material graphs, on the threads of Jobs, and keeps them in Folder. It goes before the renderer */
    [[nodiscard]] TUniquePtr<class MMaterialShaders> CreateMaterialShaders(class MJobSystem& Jobs, FStringView Folder);

    /** Makes every view forget what it keeps of the frames before: the smoothed edges, the exposure and the shadows. The frames from
        now on alone make its picture */
    void StartViewsOver() { ++ViewStart; }

    /** Starts a 3D scene in the current target, seen and lit as View says */
    void StartScene(const struct FSceneView& View, int32 InstanceScene);

    /** A new instance scene of kept meshes in numbered slots; returns its number */
    [[nodiscard]] int32 CreateInstanceScene();

    /** Lets go of the instance scene Scene and of its meshes, once this frame is drawn */
    void ReleaseInstanceScene(int32 Scene);

    /** Puts Mesh into Instance's slot of instance scene Scene; null Material uses its own */
    void SetInstance(int32 Scene, const TSharedPtr<const class AStaticMeshAsset>& Mesh,
        const TSharedPtr<const class AMaterialAsset>& Material, const struct FRenderMesh& Instance);

    /** Empties the slot Slot of the instance scene Scene; an empty slot stays empty */
    void RemoveInstance(int32 Scene, int32 Slot);

    /** Empties every slot of instance scene Scene, in place */
    void ResetInstances(int32 Scene);

    /** Outlines the meshes Outline lists over the current scene; nothing without a scene */
    void SetOutline(FRenderOutline Outline);

    /** Draws Grid over the current scene, hidden where the scene is nearer; nothing without a scene */
    void SetGrid(const FRenderGrid& Grid);

    /** Draws what Shown asks for of the wind over the ground of the current scene; nothing without a scene */
    void SetWindView(const FRenderWindView& Shown);

    /** Lights the scene with Light; of those in view, the 32 nearest the eye draw */
    void DrawLight(const struct FRenderLight& Light);

    /** Reads the scene's light at Pixel from the GPU */
    uint32 RequestLightProbe(FVector2 Pixel);

    /** The light last read from the scene drawn into Target or the window; unset before the first */
    [[nodiscard]] TOptional<FLightProbe> GetLightProbe(const class ATextureAsset* Target = nullptr) const;

    /** Where world Point shows in the current scene, in pixels; unset behind the eye */
    [[nodiscard]] TOptional<FVector2> ProjectToScreen(const FVector& Point) const;

    /** A line between two world points in the last 3D scene, Thickness pixels wide */
    void DrawLine3D(const FVector& From, const FVector& To, FColor Color, float Thickness = 1.0f,
        EDepthTest DepthTest = EDepthTest::Tested);

    /** The same with the solid head Head at To */
    void DrawArrow3D(const FVector& From, const FVector& To, FColor Color, float Thickness, const struct FDebugArrowHead& Head,
        EDepthTest DepthTest = EDepthTest::Tested);

    /** A round dot of Size pixels at At in the last 3D scene */
    void DrawPoint3D(const FVector& At, FColor Color, float Size = 6.0f, EDepthTest DepthTest = EDepthTest::Tested);

    /** Texture on a square of Size pixels at At in the last 3D scene, tinted by Tint */
    void DrawPoint3D(const class ATextureAsset& Texture, const FVector& At, float Size, FColor Tint = FColor::White(),
        EDepthTest DepthTest = EDepthTest::Tested);

    /** True when a 3D scene was started in what is drawn into now, so 3D lines and points can be drawn */
    [[nodiscard]] bool HasScene() const;

    /** Creates a texture that drawing can go into, Size pixels large */
    [[nodiscard]] TResult<TUniquePtr<class ATextureAsset>> CreateRenderTarget(FVector2 Size);

    /** Makes Texture a render target of Size pixels; false when it cannot be made */
    [[nodiscard]] bool FitRenderTarget(TUniquePtr<class ATextureAsset>& Texture, FVector2 Size);

    /** Draws into Target, or the window again when null */
    void SetRenderTarget(class ATextureAsset* Target);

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

    /** The render target drawn into, or null for the window */
    [[nodiscard]] const class ATextureAsset* GetRenderTarget() const { return Target; }

    /** The seconds since the last frame */
    [[nodiscard]] float GetFrameSeconds() const { return FrameSeconds; }

    /** The drawable area in pixels, which changes when the window is resized */
    [[nodiscard]] FVector2 GetOutputSize() const;

    /** Fills a rectangle in screen space. Position is its top-left corner */
    void FillRect(FVector2 Position, FVector2 Size, FColor Color);

    /** Draws a texture in screen space at Position, turning around its center */
    void DrawTexture(const class ATextureAsset& Texture, FVector2 Position, FVector2 Size, float RotationRadians = 0.0f,
        FColor Tint = FColor::White());

    /** Draws a texture in world space centered on Center, WorldSize centimeters large */
    void DrawSprite(const class ATextureAsset& Texture, FVector2 Center, FVector2 WorldSize, float RotationRadians = 0.0f,
        FColor Tint = FColor::White(), FVector2 RegionPosition = {}, FVector2 RegionSize = {});

    /** Draws the outline of a circle in world space, Thickness pixels wide */
    void DrawWorldCircle(FVector2 Center, float Radius, FColor Color, float Thickness = 1.0f);

    /** Draws a line in world space, Thickness pixels wide */
    void DrawWorldLine(FVector2 From, FVector2 To, FColor Color, float Thickness = 1.0f);

    /** Lights what is drawn lit from now on into the current target with Lights, on their plane as View sees it */
    void SetFlatLights(const struct FFlatLights& Lights, const FCameraView& View);

    /** Runs post processes over all that the viewport shows by now. What is drawn later lies on top. They read no depth */
    void RunPostProcesses(TArrayView<const struct FPostProcessRun> Runs);

    /** Draws screen-space triangles from Vertices, three Indices per triangle. Those that Look says are lit get
     * the light that SetFlatLights gave, and those behind fog its fog */
    void DrawTriangles(const class ATextureAsset* Texture, TArrayView<const struct FRenderVertex> Vertices,
        TArrayView<const int32> Indices, const FFlatLook& Look = FFlatLook());

    /** Draws the chunks of Tiles that View sees with the pictures of Texture, as one draw, lit and behind fog as DrawTriangles does */
    void DrawTiles(const class ATextureAsset& Texture, const struct FRenderTiles& Tiles, const FCameraView& View, const FFlatLook& Look = FFlatLook());

    /** Draws Water as View sees it Time seconds after its waves began, over what is drawn by now, which shows through it. Lit and behind fog as
     * DrawTriangles does */
    void DrawWater(const struct FRenderFlatWater& Water, const FCameraView& View, float Time);

    /** Draws a line in screen space, Thickness pixels wide */
    void DrawLine(FVector2 From, FVector2 To, FColor Color, float Thickness = 1.0f);

    /** Shows the following 2D drawing with the look of a view mode; each frame starts lit */
    void SetLook(const FViewLook& InLook);

private: // Types
    /** A part of what is drawn into, in pixels */
    struct FViewportArea final
    {
        /** Constructor */
        FViewportArea() = default;

        /** Constructor */
        FViewportArea(FVector2 InPosition, FVector2 InSize)
            : Position(InPosition)
            , Size(InSize)
        {
        }

        /** Its top-left corner */
        FVector2 Position;

        /** Its width and height */
        FVector2 Size;
    };

    /** What the last frame drew, for the trace's counters */
    struct FFrameStats final
    {
        /** The meshes drawn */
        int32 MeshDraws = 0;

        /** The 3D lines, points and billboards drawn */
        int32 ShapeDraws = 0;

        /** The 3D scenes with nothing to light, which skipped the light chain */
        int32 EmptyScenes = 0;

        /** The meshes drawn with cut-out materials */
        int32 MaskedDraws = 0;

        /** The point and spot lights drawn */
        int32 VisibleLights = 0;

        /** The point and spot lights left out because their view had too many */
        int32 DroppedLights = 0;

        /** The most lights that reach one cell of a view's light grid, and the cells with too many */
        int32 MostLightsInCell = 0;
        int32 FullLightCells = 0;
    };

private:
    /** A renderer that draws into InWindow */
    explicit MRenderer(const class MWindow& InWindow);

    /** Draws the part of Texture at SourcePosition and SourceSize into the target rectangle */
    void DrawTexturePart(const class ATextureAsset& Texture, FVector2 SourcePosition, FVector2 SourceSize,
        FVector2 TargetPosition, FVector2 TargetSize, FColor Tint, float RotationRadians);

    /** A texture per image of Images, kept by Mesh */
    TArray<uint32> CreateImageTextures(
        TArrayView<const struct FImage> Images, FStringView Name, class AStaticMeshAsset& Mesh);

    /** The scene started last in what is drawn into now, or null */
    [[nodiscard]] struct FDrawScene* FindScene();

    /** The scene started last in what is drawn into now, or null */
    [[nodiscard]] const struct FDrawScene* FindScene() const;

    /** The instance scene numbered Scene, which must exist */
    [[nodiscard]] class MInstanceScene& GetInstanceScene(int32 Scene);

    /** The copy of Mesh whose corners follow the pose of Instance, made the first time; null when it has no pose that fits, or
     * there is no room for one */
    [[nodiscard]] TSharedPtr<const class AStaticMeshAsset> FindPosedMesh(const class MInstanceScene& Instances,
        const TSharedPtr<const class AStaticMeshAsset>& Mesh, const struct FRenderMesh& Instance);

    /** Gives each mesh of Instances that follows a pose as many corners as the views of the frame need, and marks those that none
     * shows */
    void FitPoses(class MInstanceScene& Instances);

    /** The bits of a primitive's flags for the detail rules whose name has the hash Key; 0 for those that fit it */
    [[nodiscard]] uint32 GetAskedRules(uint64 Key);

    /** A copy of Rest that follows a pose, with the corners of its level CornerLevel; null when there is no room for them */
    [[nodiscard]] TSharedPtr<const class AStaticMeshAsset> MakePosed(
        const TSharedPtr<const class AStaticMeshAsset>& Rest, bool bLevels, int32 CornerLevel);

    /** Draws a quad with the corners Corners, the texture points Coordinates and the texture Texture */
    void AddQuad(const TStaticArray<FVector2, 4>& Corners, const TStaticArray<FVector2, 4>& Coordinates,
        FColor Color, uint32 Texture);

    /** Adds a shape of Type to the last scene and gives it back; null without a scene */
    struct FDrawShape* AddShape(EShapeType Type, uint32 Texture, const FVector& From, const FVector& To, FColor Color, float Size,
        EDepthTest DepthTest);

    /** The batch that the next indices join, for triangles that look as FlatLook says */
    struct FDrawBatch& GetBatch(const FFlatLook& FlatLook = FFlatLook());

    /** What GetBatch looks for: a batch without indices where the next ones start */
    [[nodiscard]] struct FDrawBatch MakeBatch(const FFlatLook& FlatLook) const;

    /** A new batch, which nothing drawn before joins */
    struct FDrawBatch& AddBatch(const FFlatLook& FlatLook);

    /** Keeps the box from Min to Max of what the viewport shows by now, for the water that is drawn next */
    void KeepPicture(FVector2 Min, FVector2 Max);

    /** The color a vertex of Color in Batch gets in the view mode of the 2D drawing */
    [[nodiscard]] FColor GetViewColor(FColor Color, const struct FDrawBatch& Batch) const;

    /** Starts drawing into the current target; Clear fills it first */
    void OpenPass(TOptional<FColor> Clear);

    /** The part of the current target drawn into */
    [[nodiscard]] FViewportArea GetViewport() const;

    /** An image on the GPU for Image with MipLevels sizes, not filled yet; fails when its bytes or size are wrong */
    [[nodiscard]] TResult<TUniquePtr<struct FVulkanImage>> MakeTextureImage(
        const struct FImage& Image, bool bSrgb, int32 MipLevels, bool bChanges, FStringView Name);

    /** Sends the frame to the GPU; with bReadBack it can be read back after */
    void Submit(bool bReadBack);

    /** Takes the vsync, shadow cache, occlusion and detail values */
    void ApplySettings();

private: // Variables
    /** The window it draws into */
    const class MWindow& Window;

    /** The settings that hold the FRenderSettings */
    class MSettingRegistry* Settings = nullptr;

    /** The rules that say how much detail each kind of thing needs */
    const class MDetailRulesRegistry* DetailRules = nullptr;

    /** True once the log says that something names rules that there are not */
    bool bToldNoRules = false;

    /** The GPU */
    TUniquePtr<class MVulkanDevice> Device;

    /** Where meshes, materials and textures live on the GPU; dies after them, before the device */
    TUniquePtr<class MVulkanAssetStore> Store;

    /** Where materials find the values of the scene */
    TUniquePtr<class MSceneValuePlaces> ScenePlaces;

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
    TUniquePtr<class ATextureAsset> White;

    /** The render target drawn into, or null for the frame */
    class ATextureAsset* Target = nullptr;

    /** The game's part of the window, while set */
    TOptional<FViewportArea> Viewport;

    /** The UI drawn over the frame, or null */
    struct ImDrawData* UI = nullptr;

    /** True once the frame was sent to the GPU */
    bool bSubmitted = false;

    /** True once it was told that some mesh has no room for its pose */
    bool bToldNoRoomForPose = false;

    /** How often StartViewsOver was called */
    uint32 ViewStart = 0;

    /** The color that each frame starts with */
    FColor ClearColor = FColor::Black();

    /** How the 2D drawing shows */
    FViewLook Look;

    /** The camera that world-space drawing uses */
    FCameraView Camera;

    /** Compiles changed shaders while the program runs; null in Shipping */
    TUniquePtr<class MShaderReloader> ShaderReloader;

    /** What the last frame drew */
    FFrameStats Stats;

    /** The light probes asked for so far; the last one's number */
    uint32 ProbeRequests = 0;

    /** The seconds since the last frame */
    float FrameSeconds = 0.0f;
};

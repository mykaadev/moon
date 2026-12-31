#pragma once

#include "Assets/Images/Types/ImagesTypes.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FDoubleVector.h"
#include "Core/Math/Types/FLinearColor.h"
#include "Core/Math/Types/FMatrix44.h"
#include "Core/Math/Types/FQuat.h"
#include "Core/Math/Types/FTransform.h"
#include "Core/Math/Types/FVector.h"
#include "Rendering/Types/FRenderFlatWater.h"
#include "Rendering/Types/FRenderParticles.h"
#include "Rendering/Types/FRenderTiles.h"
#include "World/Types/ComponentsTypes.h"
#include "World/Types/FSceneValue.h"
#include "World/Views/Types/FWorldView.h"

#include <cstring>
#include <type_traits>

// A corner of a triangle that MRenderer::DrawTriangles draws
struct FRenderVertex final
{
    /** Where it is, in screen pixels */
    FVector2 Position;

    /** Its color, which multiplies the texture */
    FColor Color = FColor::White();

    /** The point of the texture, from 0 to 1 across and down */
    FVector2 TextureCoordinate;
};

// How the triangles of a 3D view are drawn
enum class EViewSurfaces : uint8
{
    /** With their materials, in the scene's light */
    Lit,

    /** Each pixel in one color, which EViewColor chooses */
    Colors,

    /** Their edges only */
    Edges,

    /** Each surface adds its color to the pixel, the hidden ones too */
    Layers,

    /** Each surface adds its color to the pixel when it is drawn over what was there */
    Overdraw,
};

// The color of a pixel of a debug view, numbered as DebugViews.slang numbers them
enum class EViewColor : uint8
{
    /** None: the surface shows itself */
    None,

    /** Its base color, without light */
    Unlit,

    /** The light alone, on surfaces of middle gray */
    Lighting,

    /** One gray for the edges of all triangles */
    Edge,

    /** The first color of the ramp, a step for each time a pixel is drawn */
    Step,

    /** Each GPU draw in a color of its own, so the meshes and sprites that draw together share one */
    Draws,

    /** Each placed mesh in a color of its own */
    Instances,

    /** Each triangle in a color of its own */
    Triangles,

    /** The mip level that its texture reads, from full size through smaller and smaller */
    MipLevels,

    /** The level of the sun's shadow map that it reads, from the sharpest through wider and wider texels */
    ShadowLevels,

    /** Each page of the sun's shadow map in a color of its own */
    ShadowPages,

    /** Whether the page of the shadow map that it reads was drawn this frame or kept */
    ShadowUpdates,

    /** The meshes that moved this step in red, over the others in gray */
    Moved,

    /** The meshes sent to the GPU this frame in orange, over the others in gray */
    Uploaded,

    /** The meshes seen last frame, and those that the second test of occlusion culling found */
    Occlusion,

    /** How many point and spot lights reach its cell of the light grid */
    LightCells,

    /** Each cluster in a color of its own, over the meshes drawn whole in gray */
    Clusters,

    /** Each block of clusters, which culling can skip as one, in a color of its own */
    ClusterBlocks,

    /** How often the triangles of its cluster were made simpler, from the full mesh on */
    ClusterLevels,

    /** The clusters that the camera draws, and those it culls by why; for a camera with frozen culling */
    ClusterCull,

    /** How many pixels its cluster strays from the full mesh */
    DetailError,

    /** How far it moved on the picture since last frame, in pixels */
    Velocity,

    /** The way its surface faces, normal maps included: in the world for meshes, and on the picture for sprites */
    Normals,

    /** Each scene group, which culling can skip as one, in a color of its own */
    SceneGroups,
};

// How the light of a 3D view becomes the colors of the picture, numbered as Tonemap.slang numbers them
enum class ETonemapMode : uint32
{
    /** Exposed and tonemapped */
    Lit,

    /** Exposed, in false colors by stops from middle gray */
    FalseColor,

    /** The colors as they are, only encoded for the display */
    Raw,

    /** The colors as they are, which the display has already */
    Display,
};

// What a view shows of the smoothing of its edges
enum class ESmoothingView : uint8
{
    /** Nothing: the smoothed picture */
    None,

    /** How much of the frames before each pixel kept */
    History,

    /** Which pixels show something thinner than a pixel, and so keep their past */
    Thin,
};

// What a view mode changes about how a scene is drawn. The passes read only this, so a new mode needs no change in them
struct FViewLook final
{
    /** The lit scene */
    FViewLook() = default;

    /** Each pixel in the debug color InColor, shown by InTonemap */
    FViewLook(EViewColor InColor, ETonemapMode InTonemap = ETonemapMode::Display)
        : Surfaces(EViewSurfaces::Colors),
          Color(InColor),
          Tonemap(InTonemap)
    {
    }

    /** True for the scene as a player sees it, with bloom and post processes */
    [[nodiscard]] bool IsPicture() const { return Surfaces == EViewSurfaces::Lit && Tonemap == ETonemapMode::Lit; }

    /** True when it holds the scene's light, which the probe reads */
    [[nodiscard]] bool HasSceneLight() const { return Surfaces == EViewSurfaces::Lit || Tonemap == ETonemapMode::Lit; }

    /** True when it adds up what is drawn over each pixel */
    [[nodiscard]] bool HasLayers() const { return Surfaces == EViewSurfaces::Layers || Surfaces == EViewSurfaces::Overdraw; }

    /** How the triangles are drawn */
    EViewSurfaces Surfaces = EViewSurfaces::Lit;

    /** The debug color of each pixel, when the surfaces do not show themselves */
    EViewColor Color = EViewColor::None;

    /** How the light becomes the picture */
    ETonemapMode Tonemap = ETonemapMode::Lit;

    /** What it shows of the smoothing of edges */
    ESmoothingView Smoothing = ESmoothingView::None;

    /** True when its color needs to know the cluster of each pixel */
    bool bClusters = false;

    /** True when the clusters that culling leaves out are drawn too */
    bool bCulledClusters = false;

    /** The colors that the shaders draw with, in display space; none for a look without a ramp */
    TArrayView<const FColor> Ramp = {};
};

// The scene's light at one pixel of a view, read back from the GPU
struct FLightProbe final
{
    /** The pixel, from the top-left corner of the view */
    FVector2 Pixel;

    /** The light there in nits, per color */
    FLinearColor Light;

    /** Its luminance, in nits */
    float Luminance = 0.0f;

    /** The exposure value at ISO 100 that a light meter gives for it */
    float Ev100 = 0.0f;

    /** Stops above (positive) or below middle gray, as the view is exposed */
    float Stops = 0.0f;

    /** The view's exposure value at ISO 100 */
    float ViewEv100 = 0.0f;

    /** The number RequestLightProbe returned when this reading was asked for */
    uint32 Request = 0;

    /** How many places in a pixel the frames look at in turn when edges are smooth */
    static constexpr int32 PlaceCount = 8;

    /** The pixel as the picture shows it */
    FColor Shown;

    /** The place in the pixel that the last frame looked at, as LAntiAliasingLibrary counts them; unset without smooth edges */
    TOptional<int32> Place;

    /** What the last frame that looked at each place saw there; unset until one did */
    TStaticArray<TOptional<FColor>, PlaceCount> Seen;
};

// Whether a shape drawn in a 3D scene is hidden behind the scene's surfaces
enum class EDepthTest : uint8
{
    Tested, // Hidden where the scene is nearer
    OnTop,  // Always seen
};

// What a shape drawn in a 3D scene is
enum class EShapeType : uint32
{
    Line,      // A line between two points, some pixels wide
    Point,     // A dot some pixels across, or a square with a texture
    Billboard, // A textured square facing the eye, some centimeters across
    Arrow,     // A line with a solid head at its end
};

// A rectangle of texels in a shadow map, from its top-left corner
struct FShadowMapArea final
{
    /** The first column and row, in texels */
    int32 Left = 0;
    int32 Top = 0;

    /** The texels across and down; 0 for an empty area */
    int32 Width = 0;
    int32 Height = 0;
};

// The stars that a view sees behind its sky
struct FRenderStars final
{
    /** How the whole sky of stars is turned: its up axis points at the pole star */
    FQuat Rotation;

    /** How bright the stars are on the screen, and the Milky Way; 0 for none */
    float Brightness = 1.0f;
    float MilkyWay = 1.0f;
};

// The moon that a view sees in its sky. Its phase follows from where the sky's sun is
struct FRenderMoon final
{
    /** Its light travels along the forward axis, and the up axis is its north */
    FQuat Rotation;

    /** How large it is, as times the real one */
    float Size = 2.0f;

    /** Its light on the ground when it is full and overhead, in lux, times its color */
    FLinearColor Light;
};

// The layer of clouds that a view sees in its sky
struct FRenderClouds final
{
    /** How much of the sky they cover, how thick they are, and how large each is */
    float Coverage = 0.4f;
    float Density = 1.0f;
    float Size = 1.0f;

    /** How high above the sky's ground their bottoms are, in kilometers */
    float Bottom = 1.5f;
    float Thickness = 1.5f;

    /** Where the eye is over them, which the wind moves, in kilometers */
    FVector2 Place;

    /** True when they throw shadows */
    bool bCastShadows = true;
};

// The air a view sees the sky through, worked out on the GPU
struct FRenderSky final
{
    /** The direction the sky's sun light travels, and its noon ground light in lux */
    FVector SunDirection = FVector(0.0f, 0.0f, -1.0f);
    FLinearColor SunLight;

    /** The stars, the moon and the clouds; unset for none */
    TOptional<FRenderStars> Stars;
    TOptional<FRenderMoon> Moon;
    TOptional<FRenderClouds> Clouds;

    /** True when the view's own sun is the moon */
    bool bMoonlight = false;

    /** How high the eye is above the ground, in kilometers */
    float Height = 0.0f;

    /** The planet's radius, in kilometers */
    float PlanetRadius = 6360.0f;

    /** How much air there is, and how much dust and water it carries */
    float AirDensity = 1.0f;
    float Haze = 1.0f;

    /** How much of the light the ground sends back up, per color */
    FLinearColor GroundColor;

    /** True to draw the planet's ground below the horizon */
    bool bShowGround = false;

    /** True to fade far surfaces into the sky behind them */
    bool bFadeDistance = true;
};

// A fog a view looks through, thick below a height and thinner above it
struct FRenderFog final
{
    /** How high the eye is above the height where the fog starts to thin, in centimeters */
    float Above = 0.0f;

    /** How far one sees in the thickest fog, until a fiftieth of the contrast is left, in centimeters */
    float Visibility = 100000.0f;

    /** The height over which the fog thins to about a third, in centimeters */
    float Height = 1000.0f;

    /** The share of light that it sends on, per color */
    FLinearColor Color;

    /** True when the sun's shadows cut beams out of the fog */
    bool bLightShafts = true;
};

// How the air of a wind source moves
enum class EWindFlow : uint8
{
    Along,   // along the forward arrow, as from a fan
    Outward, // away from the middle, as from a blast
    Around,  // around the up arrow, as in a whirl
};

// A ball of moving air, strongest in its middle
struct FRenderWindSource final
{
    /** Its middle, and how far it reaches, in centimeters */
    FVector Place;
    float Radius = 1.0f;

    /** The arrow that it blows along or around, of length 1 */
    FVector Direction = FVector(1.0f, 0.0f, 0.0f);

    /** The most that it moves the air, in centimeters per second */
    float Speed = 0.0f;

    /** Which way the air moves in it */
    EWindFlow Flow = EWindFlow::Along;

    /** True when both move the same air the same way */
    [[nodiscard]] bool operator==(const FRenderWindSource& Other) const = default;
};

// A ball that plants lean away from
struct FRenderPusher final
{
    /** Its middle, and how far it reaches, in centimeters */
    FVector Place;
    float Radius = 1.0f;

    /** True when both push at the same place */
    [[nodiscard]] bool operator==(const FRenderPusher& Other) const = default;
};

// The wind over a scene. LWindFieldLibrary tells what it does at a place
struct FRenderWind final
{
    /** The way it blows, along the ground, of length 1 */
    FVector2 Direction = FVector2(1.0f, 0.0f);

    /** How far it blew since the start, which moves its gusts, and how far the world's origin moved, in centimeters */
    FVector2 Drift;
    FVector Origin;

    /** Its speed, in centimeters per second; 0 when only the sources move the air */
    float Speed = 0.0f;

    /** How much of the speed comes and goes, from 0 to 1, and how large one gust is, in centimeters */
    float Gusts = 0.0f;
    float GustSize = 2000.0f;

    /** The time that swings go by, in seconds, from 0 to TimeAround */
    float Time = 0.0f;

    /** What moves the air at some places, and what pushes plants aside. A view uses the first MaxSources and MaxPushers */
    TArray<FRenderWindSource> Sources;
    TArray<FRenderPusher> Pushers;

    /** What solid things change of the wind, in the last two steps of the air, and how far it is from the first to the second, from
     * 0 to 1. Null where nothing stands in its way */
    TSharedPtr<const struct FWindGrid> Grids[2];
    float GridShare = 1.0f;

    /** How many sources and pushers a view uses */
    static constexpr int32 MaxSources = 8;
    static constexpr int32 MaxPushers = 64;

    /** How far from the eye plants are pushed aside, in centimeters, and the most and the least that it can be */
    float PushRange = 1600.0f;
    static constexpr float LeastPushRange = 400.0f;
    static constexpr float MostPushRange = 6400.0f;

    /** After how many seconds what was pushed aside stands again */
    static constexpr float PushLasts = 10.0f;

    /** After this many seconds the time starts again at 0, with every swing where it began */
    static constexpr float TimeAround = 1000.0f;

    /** True when both are the same wind at the same moment */
    [[nodiscard]] bool operator==(const FRenderWind& Other) const = default;
};

// What one module's post process reads this frame, after FPostProcessInput: a struct of its own, as bytes
struct FPostProcessParameters final
{
    /** The most bytes it may hold: what the push constants leave after the input */
    static constexpr int32 MaxBytes = 96;

    /** Copies Value in; it must be plain data laid out as the shader's struct, at most MaxBytes */
    template <typename ValueType>
    void Set(const ValueType& Value)
    {
        static_assert(std::is_trivially_copyable_v<ValueType>, "A post process reads plain data.");
        static_assert(sizeof(ValueType) <= MaxBytes, "A post process reads at most 96 bytes.");
        std::memcpy(Bytes, &Value, sizeof(ValueType));
    }

    /** The bytes, zero past what Set copied */
    alignas(16) uint8 Bytes[MaxBytes] = {};
};

// A post process that runs for a view this frame
struct FPostProcessRun final
{
    /** Its index in MPostProcessRegistry' descs */
    int32 Pass = 0;

    /** What its shader reads */
    FPostProcessParameters Parameters;
};

// How a 3D scene is seen and lit: the eye, its lens and exposure, the sun and the sky
struct FSceneView final
{
    /** Where the eye is, in centimeters */
    FVector Eye;

    /** Which way it looks: along its forward axis */
    FQuat Rotation;

    /** Flat or with perspective */
    ECameraProjection Projection = ECameraProjection::Perspective;

    /** The vertical field of view in degrees, with perspective */
    float FieldOfView = 60.0f;

    /** How many centimeters the shorter side shows, without perspective */
    float ViewSize = 1000.0f;

    /** The nearest distance seen, in centimeters */
    float NearClip = 10.0f;

    /** The time that waves go by, in seconds, from 0 to TimeAround */
    float Time = 0.0f;

    /** After this many seconds the time starts again at 0, with every wave where it began */
    static constexpr float TimeAround = 4096.0f;

    /** The values that all materials of the scene can read */
    TArray<FSceneValue> Values;

    /** The direction the sun's light travels */
    FVector SunDirection = FVector(0.0f, 0.0f, -1.0f);

    /** The sun's light in lux, times its color; black for no sun */
    FLinearColor SunLight;

    /** The sky's light in nits, times its color */
    FLinearColor SkyLight;

    /** How much of the sun's and the sky's light the ground sends back up */
    FLinearColor GroundAlbedo;

    /** The sky around the scene, giving the light from all around; unset for none */
    TOptional<FRenderSky> Sky;

    /** The fog the scene lies in; unset for none */
    TOptional<FRenderFog> Fog;

    /** The wind that moves what its material lets sway; unset for none */
    TOptional<FRenderWind> Wind;

    /** The particles of effects, one entry per emitter */
    TArray<FRenderParticles> Particles;

    /** The grids of tiles, such as the ground of a 2D scene */
    TArray<FRenderTiles> Tiles;

    /** The water among the sprites of a 2D scene */
    TArray<FRenderFlatWater> Waters;

    /** How the eye exposes the scene's light and turns it into display colors */
    FExposureSettings Exposure;

    /** The share of the scene's light that bloom spreads around, from 0 to 1 */
    float BloomIntensity = 0.04f;

    /** The post processes that run after the tonemap, in order; only the lit view runs them */
    TArray<FPostProcessRun> PostProcesses;

    /** True when the sun casts shadows */
    bool bSunShadows = false;

    /** How the sun's shadows are drawn */
    FShadowSettings Shadows;

    /** What the view mode changes */
    FViewLook Look;

    /** World to clip space relative to another eye, to cull by; unset to cull by what it sees */
    TOptional<FMatrix44> CullViewProjection;

    /** Where the eye is, seen from the eye that CullViewProjection belongs to, in centimeters */
    FVector CullEyeOffset;

    /** World to clip space over a viewport of ViewportSize pixels, relative to the eye */
    [[nodiscard]] FMatrix44 GetViewProjection(FVector2 ViewportSize) const;

    /** The width and height shown at Depth over a viewport of ViewportSize pixels */
    [[nodiscard]] FVector2 GetShownSize(FVector2 ViewportSize, float Depth) const;

    /** The tangent of half the vertical field of view, kept between 1 and 170 degrees */
    [[nodiscard]] float GetTanHalfFieldOfView() const;

    /** The view as the systems of a world know it, whatever the shape of the picture */
    [[nodiscard]] FWorldView GetWorldView() const;

    /** True with perspective, false for a flat view */
    [[nodiscard]] bool IsPerspective() const { return Projection == ECameraProjection::Perspective; }

    /** The direction that the middle of the picture looks along */
    [[nodiscard]] FVector GetForward() const { return Rotation.RotateVector(FVector::Forward()); }

    /** The way from the picture's middle to its right edge, a centimeter in front of the eye */
    [[nodiscard]] FVector GetPictureRight(FVector2 ViewportSize) const
    {
        return Rotation.RotateVector(FVector::Right()) * (GetShownSize(ViewportSize, 1.0f).X * 0.5f);
    }

    /** The same to the picture's top edge */
    [[nodiscard]] FVector GetPictureUp(FVector2 ViewportSize) const
    {
        return Rotation.RotateVector(FVector::Up()) * (GetShownSize(ViewportSize, 1.0f).Y * 0.5f);
    }
};

// What frozen culling keeps of the view it froze
struct FFrozenCulling final
{
    /** World to clip space, relative to the frozen eye */
    FMatrix44 ViewProjection;

    /** Where the frozen eye is, in the universe, so moving the world's origin leaves it in place */
    FDoubleVector Eye;

    /** The corners of what it saw, relative to the frozen eye: four near, then four far */
    TStaticArray<FVector, 8> Corners;

    /** The serial number of the world it froze in */
    uint64 World = 0;
};

// A point or spot light as it is drawn this frame, in the world
struct FRenderLight final
{
    /** Where it is, in centimeters */
    FVector Position;

    /** The direction it shines along, for a spot light */
    FVector Direction = FVector(1.0f, 0.0f, 0.0f);

    /** Its brightness along its axis in candela, times its color */
    FLinearColor Intensity;

    /** How far it reaches, in centimeters; a light reaching 0 gives no light */
    float Range = 0.0f;

    /** The cosine of the angle from its axis inside which it shines fully */
    float CosInner = -1.0f;

    /** The cosine of the angle where its light ends; below -1 for a point light */
    float CosOuter = -2.0f;

    /** How it shines in a 2D scene */
    FFlatLightSettings Flat;
};

// One mesh to draw and how it looks, as it is this frame
struct FRenderMesh final
{
    /** The mesh */
    FAssetId Mesh;

    /** The material that takes the place of the mesh's own ones; empty for those */
    FAssetId Material;

    /** Where it is, in the world */
    FTransform Transform;

    /** Multiplies its base color */
    FColor Tint = FColor::White();

    /** True when it casts shadows from the sun */
    bool bCastShadows = true;

    /** True for a cube whose round edges keep their width under any scale */
    bool bKeepRoundEdges = false;

    /** Multiplies the light it gives off */
    float EmissiveScale = 1.0f;

    /** Which cell of its numbered images it shows */
    int32 Cell = 0;

    /** True when it moved this step */
    bool bMoved = false;

    /** The entity number it draws, which colors it in the Instances view */
    uint32 Id = 0;

    /** The instance slot it fills in the renderer, the same from frame to frame while its entity draws */
    int32 Slot = IndexNone;

    /** 0 to draw the mesh's body; else the key of the one part it draws, from the part's name */
    uint64 PartKey = 0;

    /** 0 for the detail rules that fit it; else the hash of the name of those that it asks for */
    uint64 RulesKey = 0;

    /** The pose that its bones have; null to draw it at rest */
    TSharedPtr<const struct FMeshPose> Pose;
};

// The meshes a tool outlines over the scene: the selection and the mouse hover
struct FRenderOutline final
{
    /** The entities drawn with the full outline */
    TArray<uint32> Selected;

    /** The entities drawn with the faint outline */
    TArray<uint32> Hovered;

    /** The outline's color, in display values */
    FColor Color = FColor::White();

    /** Pixels per point of the display, which widens the lines */
    float Scale = 1.0f;

    /** True when nothing is outlined, so the scene skips the outline's passes */
    [[nodiscard]] bool IsEmpty() const { return Selected.IsEmpty() && Hovered.IsEmpty(); }
};

// A grid of squares on a world plane, drawn over the scene to the horizon
struct FRenderGrid final
{
    /** The corner the squares are counted from, in centimeters of the world */
    FDoubleVector Origin;

    /** The plane's two sides, each of length 1 and square to the other; the ground unless set */
    FVector AxisX = FVector(1.0f, 0.0f, 0.0f);
    FVector AxisY = FVector(0.0f, 1.0f, 0.0f);

    /** The lines' color, and that of the lines through the origin along AxisX and AxisY */
    FColor Color = FColor::White();
    FColor ColorX = FColor::White();
    FColor ColorY = FColor::White();

    /** Pixels per point of the display: the least width of a line */
    float Scale = 1.0f;
};

// What a view shows of the wind over its ground
struct FRenderWindView final
{
    /** An arrow in each cell of the ground, the way the air moves there and as long as it is fast */
    bool bArrows = false;

    /** How fast the air moves, as colors */
    bool bGusts = false;

    /** What was pushed aside, and which way */
    bool bPushes = false;

    /** True when it shows nothing, which costs nothing */
    [[nodiscard]] bool IsEmpty() const { return !bArrows && !bGusts && !bPushes; }
};

// A texture loaded into GPU memory from an image, as the textures view lists it
struct FResidentTexture final
{
    /** The name it was made with, such as its asset's */
    FString Name;

    /** How its pixels are stored */
    EImageFormat Format = EImageFormat::Rgba8;

    /** True when it is read as sRGB */
    bool bSrgb = false;

    /** The width and height of its full size, in pixels, and how many sizes it holds */
    int32 Width = 0;
    int32 Height = 0;
    int32 MipCount = 1;

    /** The GPU memory all its sizes take, in bytes */
    int64 Bytes = 0;
};

// What a material reads from an image
enum class EMaterialImage : uint8
{
    Color,   // Colors
    CutOut,  // Colors, whose alpha says where the surface has holes: its smaller sizes have as few of them
    Numbers, // Numbers, such as a roughness or a normal
};

// Finds the texture of the image asset Id; null when it has none
using FFindAssetTexture = TFunction<TSharedPtr<class ATextureAsset>(FAssetId Id, EMaterialImage Read)>;

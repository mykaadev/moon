#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Components/ComponentsTypes.h"
#include "World/MEntity.h"

// The name of an entity, for people and for MWorld::Find. Every entity has one
struct FNameComponent final
{
    /** The name */
    MPROPERTY(EditAnywhere)
    FString Name{};
};

// Where an entity is. Gameplay writes Local; the world computes World after each step, from
// Local and the parent's World, and keeps the step before in PreviousWorld for smooth drawing
struct FTransformComponent final
{
    /** Relative to the parent, or to the world without one */
    MPROPERTY(EditAnywhere)
    FTransform Local{};

    /** In the world, after the last step. Read it; the world writes it */
    FTransform World{};

    /** In the world, one step earlier, for blending between steps */
    FTransform PreviousWorld{};

    /** The transform pass that computed World, so each transform is computed once */
    uint64 Pass = 0;

    /** True once World has been computed */
    bool bHasWorld = false;

    /** Set after moving the entity a long way at once, such as through a portal: the next update does not blend from the old place */
    bool bTeleport = false;

    /** True while World moved and its blending has not restarted yet */
    bool bMoved = false;
};

// The lasting id of an authored entity. Set it through MEntity::SetId
struct FEntityIdComponent final
{
    /** The id */
    FEntityId Id{};
};

// Marks an entity that is switched off: it is not drawn, nor are its children, and
// behaviors that check MEntity::IsActive leave it alone. Set it through MEntity::SetActive
struct FEntityInactiveComponent final
{
};

// Marks an entity that a subsystem or tool made and that belongs to what made it, usually
// as its child, such as a scattered rock: tools never save, select, capture or copy it, and
// what made it replaces it whenever it likes
struct FGeneratedComponent final
{
};

// The settings of a scene, held by one entity of the scene: its 2D plane, the color behind
// everything, and notes for people
struct MSTRUCT(DisplayName("World Settings")) FSceneSettingsComponent final
{
    /** The 2D plane: the editor looks at it from above or from the front */
    MPROPERTY(EditAnywhere, Tooltip("The scene's 2D plane: top-down on XY, or a side view on YZ"))
    EScenePlane Plane = EScenePlane::TopDown;

    /** The color where nothing is drawn */
    MPROPERTY(EditAnywhere, Tooltip("The color behind everything, where nothing is drawn"))
    FColor Background = FColor::FromHex(0x111317);

    /** How sprites of the same draw order are ordered */
    MPROPERTY(EditAnywhere, Category("Rendering"), Tooltip("Sprites of the same draw order: by texture, so they draw together, or lower on the screen on top"))
    ESpriteSort SpriteSort = ESpriteSort::DrawOrder;

    /** How far the camera may go from the world's origin before the origin moves to it, in centimeters; 0 keeps the origin where it is */
    MPROPERTY(EditAnywhere, Category("Large Worlds"), ClampMin(0), Tooltip("When the view camera goes this far from the origin, in centimeters, the origin moves to it, so locations stay precise; 0 never moves it"))
    float OriginShiftDistance = 0.0f;

    /** Notes about the scene */
    MPROPERTY(EditAnywhere, Tooltip("Notes about the scene, for people"))
    FString Notes{};
};

// Marks an entity of a prefab instance: the prefab, where in the prefab the entity comes from,
// and the instance's root. A scene saves an instance as one object, its root, with only what
// differs from the prefab, so a change to the prefab reaches every instance where it did not
// change the value itself
struct FPrefabLinkComponent final
{
    /** The prefab asset, or a scene placed as an instance */
    FAssetId Prefab{};

    /** Where in the prefab the entity comes from: empty for the root, else the ids of the prefab's objects down to it, joined by _ */
    FString Path{};

    /** The id of the instance's root */
    FEntityId Root{};
};

// The Outliner folder of an entity, such as "Enemies". Folders only organise the editor's
// Outliner: they have no transform and do not change the game. Set it through
// MEntity::SetFolder
struct FEntityFolderComponent final
{
    /** The folder */
    FString Folder{};
};

// Places an entity under another one: it moves with its parent. Set it through
// MEntity::SetParent, which refuses loops
struct FParentComponent final
{
    /** The parent */
    MEntity Parent{};
};

// A picture drawn flat on the scene's plane, at the entity's world transform. The engine
// draws sprites; gameplay sets them up
struct FSpriteComponent final
{
    /** The texture, an asset id */
    MPROPERTY(EditAnywhere, AssetType("Texture"))
    FAssetId Texture{};

    /** The size, in centimeters: X along the entity's forward axis, the texture's width; Y along its right axis, the texture's height */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    FVector2 Size = {100.0f, 100.0f};

    /** Multiplies the texture's colors */
    MPROPERTY(EditAnywhere)
    FColor Tint = FColor::White();

    /** Sprites with a higher draw order are drawn on top */
    MPROPERTY(EditAnywhere)
    int32 DrawOrder = 0;

    /** False to hide the sprite without removing it */
    MPROPERTY(EditAnywhere)
    bool bVisible = true;

    /** The corner of the part of the texture it shows, in the texture's pixels from its top left; a flipbook sets it */
    MPROPERTY(EditAnywhere, Category("Region"))
    FVector2 RegionPosition{};

    /** The size of the part of the texture it shows, in pixels; zero shows the whole texture */
    MPROPERTY(EditAnywhere, Category("Region"), ClampMin(0.0f))
    FVector2 RegionSize{};
};

// What the player sees: the engine draws the world from the active camera with the highest
// priority, looking down at the scene's plane
struct FCameraComponent final
{
    /** How much of the world fits on the shorter side of the screen, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(1.0f))
    float ViewSize = 1000.0f;

    /** Of two active cameras, the one with the higher priority is used */
    MPROPERTY(EditAnywhere)
    int32 Priority = 0;

    /** False to stop using this camera */
    MPROPERTY(EditAnywhere)
    bool bActive = true;

    /** Flat, as for 2D, or with perspective, as for 3D. Meshes are seen from the camera's location along its forward axis */
    MPROPERTY(EditAnywhere, Category("Lens"))
    ECameraProjection Projection = ECameraProjection::Orthographic;

    /** The vertical field of view in degrees, with perspective */
    MPROPERTY(EditAnywhere, Category("Lens"), ClampMin(1.0f), ClampMax(170.0f))
    float FieldOfView = 60.0f;

    /** The nearest distance it sees, in centimeters */
    MPROPERTY(EditAnywhere, Category("Lens"), ClampMin(0.01f))
    float NearClip = 10.0f;

    /** True to follow the brightness of what it sees, as an eye does */
    MPROPERTY(EditAnywhere, Category("Exposure"))
    bool bAutoExposure = true;

    /** The exposure value at ISO 100 when not automatic: 15 for a sunny day, 12 for overcast, 7 for a lit room, -2 for moonlight */
    MPROPERTY(EditAnywhere, Category("Exposure"))
    float ExposureValue = 15.0f;

    /** Stops brighter (above 0) or darker (below 0), automatic or not */
    MPROPERTY(EditAnywhere, Category("Exposure"))
    float ExposureCompensation = 0.0f;

    /** The darkest and brightest exposure values that automatic exposure goes to */
    MPROPERTY(EditAnywhere, Category("Exposure"))
    float MinimumExposureValue = -4.0f;
    MPROPERTY(EditAnywhere, Category("Exposure"))
    float MaximumExposureValue = 18.0f;

    /** How fast automatic exposure follows a change, per second */
    MPROPERTY(EditAnywhere, Category("Exposure"), ClampMin(0.01f))
    float AdaptationSpeed = 1.5f;

    /** How scene light becomes display colors */
    MPROPERTY(EditAnywhere, Category("Exposure"))
    ETonemapper Tonemapper = ETonemapper::AgX;

    /** The share of light that spreads around bright light, as in a real lens: 0 for none. Only light far brighter than its surroundings shows a glow */
    MPROPERTY(EditAnywhere, Category("Bloom"), ClampMin(0.0f), ClampMax(1.0f))
    float BloomIntensity = 0.04f;
};

// A 3D model drawn at the entity's world transform
struct FStaticMeshComponent final
{
    /** The mesh, an asset id */
    MPROPERTY(EditAnywhere, AssetType("Mesh"))
    FAssetId Mesh{};

    /** Multiplies the base color of its materials */
    MPROPERTY(EditAnywhere)
    FColor Tint = FColor::White();

    /** Multiplies the light its glowing materials give off, such as a lamp that must outshine sunlit paint */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("Multiplies the nits its glowing materials give off: above 1 for a lamp that must outshine sunlit paint"))
    float EmissiveScale = 1.0f;

    /** False to hide the mesh without removing it */
    MPROPERTY(EditAnywhere)
    bool bVisible = true;

    /** True to cast shadows from the sun */
    MPROPERTY(EditAnywhere)
    bool bCastShadows = true;
};

// Light from far away that reaches everything from one direction, as sunlight does. It shines
// along the entity's forward axis
struct FDirectionalLightComponent final
{
    /** How much light falls on a surface facing it, in lux: 100000 for the sun at noon, 0.3 for the full moon */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float Illuminance = 100000.0f;

    /** Its color */
    MPROPERTY(EditAnywhere)
    FColor Color = FColor::White();

    /** True to cast shadows */
    MPROPERTY(EditAnywhere, Category("Shadows"))
    bool bCastShadows = true;

    /** How far from the camera shadows reach, in centimeters: about 20000 for a street, 200000 for a valley */
    MPROPERTY(EditAnywhere, Category("Shadows"), ClampMin(100.0f))
    float ShadowDistance = 20000.0f;

    /** How many cascades split that distance; more keep near shadows sharp further out */
    MPROPERTY(EditAnywhere, Category("Shadows"), ClampMin(1), ClampMax(4))
    int32 CascadeCount = 4;

    /** How the cascades split it: 0 into even lengths, 1 into lengths that grow by the same factor, keeping more detail near the camera */
    MPROPERTY(EditAnywhere, Category("Shadows"), ClampMin(0.0f), ClampMax(1.0f))
    float CascadeDistribution = 0.8f;

    /** Texels across each cascade's shadow map */
    MPROPERTY(EditAnywhere, Category("Shadows"), ClampMin(256), ClampMax(4096))
    int32 ShadowResolution = 2048;

    /** Moves surfaces toward the sun before they are tested, in shadow texels: more removes stripes on lit surfaces, too much lifts shadows off their casters */
    MPROPERTY(EditAnywhere, Category("Shadows"), ClampMin(0.0f))
    float DepthBias = 1.0f;

    /** Moves surfaces out along their normals before they are tested, in shadow texels: more removes stripes on slanted surfaces */
    MPROPERTY(EditAnywhere, Category("Shadows"), ClampMin(0.0f))
    float NormalBias = 1.5f;
};

// Light from the whole sky, the same from every direction
struct FSkyLightComponent final
{
    /** How bright the sky is, in nits: about 5000 for a clear day, 0.001 for a night with no moon */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float Luminance = 5000.0f;

    /** Its color */
    MPROPERTY(EditAnywhere)
    FColor Color = FColor::FromHex(0xBBD4FF);
};

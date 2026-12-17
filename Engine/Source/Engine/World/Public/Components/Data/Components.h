#pragma once

#include "Assets/FAssetId.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Components/ComponentsTypes.h"
#include "CoreMinimal.h"
#include "World/MEntity.h"

// The name of an entity, for people and for MWorld::FindEntity. Every entity has one
struct FNameComponent final
{
    /** The name */
    MPROPERTY(EditAnywhere)
    FString Name;
};

// Where an entity is. Gameplay writes Local; the world computes World after each step, from
// Local and the parent's World, and keeps the step before in PreviousWorld for smooth drawing
struct FTransformComponent final
{
    /** Relative to the parent, or to the world without one */
    MPROPERTY(EditAnywhere)
    FTransform Local;

    /** In the world, after the last step. Read it; the world writes it */
    FTransform World;

    /** In the world, one step earlier, for blending between steps */
    FTransform PreviousWorld;

    /** The transform pass that computed World, so each transform is computed once */
    uint64 Pass = 0;

    /** True once World has been computed */
    bool bHasWorld = false;

    /** Set after moving the entity a long way at once, such as through a portal: the next update does not blend from the old place */
    bool bTeleport = false;

    /** True when World was last computed for a teleport, of the entity or of a parent computed with it: the move does not blend */
    bool bLastMoveTeleported = false;

    /** How many times a teleport moved World, so what reads it now and then misses none */
    uint32 Teleports = 0;

    /** True while World moved and its blending has not restarted yet */
    bool bMoved = false;
};

// The lasting id of an authored entity. Set it through MEntity::SetId
struct FEntityIdComponent final
{
    /** The id */
    FEntityId Id;
};

// Marks an entity that is switched off: it is not drawn, nor are its children, and
// behaviors that check MEntity::IsActive leave it alone. Set it through MEntity::SetActive
struct FEntityInactiveComponent final
{
};

// Marks an entity that a subsystem or tool made and that belongs to what made it, usually
// as its child, such as a terrain's chunk: tools never save, select, capture or copy it, and
// what made it replaces it whenever it likes
struct FGeneratedComponent final
{
    /** Which of its maker's pieces it is, such as a terrain chunk's number, so the maker can keep what did not change */
    uint64 Key = 0;
};

// The settings of a scene, held by one entity of the scene: its 2D plane, the color behind
// everything, and notes for people
struct MSTRUCT(DisplayName("World Settings")) FSceneSettingsComponent final
{
    /** The 2D plane: the editor looks at it from above or from the front */
    MPROPERTY(EditAnywhere, Tooltip("The scene's 2D plane: top-down on XY, or a side view on YZ"))
    EScenePlane Plane = EScenePlane::TopDown;

    /** The color where nothing is drawn */
    MPROPERTY(EditAnywhere, Tooltip("The color behind everything, where nothing is drawn. A Sky covers it"))
    FColor Background = FColor::FromHex(0x111317);

    /** How sprites of the same draw order are ordered */
    MPROPERTY(EditAnywhere, Category("Rendering"), Tooltip("Sprites of the same draw order: by texture, so they draw together, or lower on the screen on top"))
    ESpriteSort SpriteSort = ESpriteSort::DrawOrder;

    /** How far the camera may go from the world's origin before the origin moves to it, in centimeters; 0 keeps the origin where it is */
    MPROPERTY(EditAnywhere, Category("Large Worlds"), ClampMin(0), Tooltip("When the view camera goes this far from the origin, in centimeters, the origin moves to it, so locations stay precise; 0 never moves it"))
    float OriginShiftDistance = 0.0f;

    /** Notes about the scene */
    MPROPERTY(EditAnywhere, Tooltip("Notes about the scene, for people"))
    FString Notes;
};

// Marks an entity of a prefab instance: the prefab, where in the prefab the entity comes from,
// and the instance's root. A scene saves an instance as one object, its root, with only what
// differs from the prefab, so a change to the prefab reaches every instance where it did not
// change the value itself
struct FPrefabLinkComponent final
{
    /** The prefab asset, or a scene placed as an instance */
    FAssetId Prefab;

    /** Where in the prefab the entity comes from: empty for the root, else the ids of the prefab's objects down to it, joined by _ */
    FString Path;

    /** The id of the instance's root */
    FEntityId Root;

    [[nodiscard]] bool operator==(const FPrefabLinkComponent& Other) const = default;
};

// What an entity's object file says that the scene cannot use now, because the prefab that it needs
// cannot be read. Saving the entity writes it back, so an instance is whole again once its prefab is there
struct FUnreadObjectComponent final
{
    /** For an instance's root, the text of its object file, which holds the values that no entity took; else empty */
    FString Object;

    /** True when the instance's own prefab could not be read, so the instance is only its root with the values that Object gives it */
    bool bPrefabMissing = false;

    /** The id of the parent that the file names and the scene does not have; invalid when it has it */
    FEntityId Parent;

    [[nodiscard]] bool operator==(const FUnreadObjectComponent& Other) const = default;
};

// The Outliner folder of an entity, such as "Enemies". Folders only organise the editor's
// Outliner: they have no transform and do not change the game. Set it through
// MEntity::SetFolder
struct FEntityFolderComponent final
{
    /** The folder */
    FString Folder;
};

// Places an entity under another one: it moves with its parent. Set it through
// MEntity::SetParent, which refuses loops
struct FParentComponent final
{
    /** The parent */
    MEntity Parent;
};

// A picture drawn flat on the scene's plane, at the entity's world transform. The engine
// draws sprites; gameplay sets them up
struct FSpriteComponent final
{
    /** The texture, an asset id */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture))
    FAssetId Texture;

    /** The size, in centimeters: X along the entity's forward axis, the texture's width; Y along its right axis, the texture's height */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    FVector2 Size = FVector2(100.0f, 100.0f);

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
    FVector2 RegionPosition;

    /** The size of the part of the texture it shows, in pixels; zero shows the whole texture */
    MPROPERTY(EditAnywhere, Category("Region"), ClampMin(0.0f))
    FVector2 RegionSize;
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

    /** How it exposes scene light and turns it into display colors */
    MPROPERTY(EditAnywhere, Category("Exposure"))
    FExposureSettings Exposure;

    /** The share of light that spreads around bright light, as in a real lens: 0 for none. Only light far brighter than its surroundings shows a glow */
    MPROPERTY(EditAnywhere, Category("Bloom"), ClampMin(0.0f), ClampMax(1.0f))
    float BloomIntensity = 0.04f;
};

// A 3D model drawn at the entity's world transform
struct FStaticMeshComponent final
{
    /** The mesh, an asset id */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Mesh))
    FAssetId Mesh;

    /** Empty to draw the mesh's body; else the name of one of its parts, such as PART_Dish, drawn alone where the entity is, so the part moves with it */
    MPROPERTY(EditAnywhere, MeshPartOf("Mesh"), Tooltip("Empty draws the mesh's body; the name of a part (a PART_ node) draws only that piece, moved by this entity"))
    FString Part;

    /** The material of its whole surface, in place of the mesh's own ones; empty for those */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Material),
        Tooltip("The material of its whole surface. Empty draws the materials that the mesh comes with"))
    FAssetId Material;

    /** Multiplies the base color of its materials; its alpha is not used */
    MPROPERTY(EditAnywhere, Tooltip("Multiplies the base color of its materials. Only red, green and blue count"))
    FColor Tint = FColor::White();

    /** Multiplies the light its glowing materials give off, such as a lamp that must outshine sunlit paint; 0 also turns off the lights inside it */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("Multiplies the nits its glowing materials give off: above 1 for a lamp that must outshine sunlit paint. The lights inside the mesh keep their own brightness; 0 turns them off"))
    float EmissiveScale = 1.0f;

    /** Which cell of its materials' numbered images it shows, counted across then down from 0 */
    MPROPERTY(EditAnywhere, ClampMin(0), Tooltip("Picks the cell of a numbered image, such as a crate's label: counted across, then down, from 0"))
    int32 Cell = 0;

    /** False to hide the mesh without removing it */
    MPROPERTY(EditAnywhere)
    bool bVisible = true;

    /** True to cast shadows from the sun */
    MPROPERTY(EditAnywhere)
    bool bCastShadows = true;

    /** True to keep the round edges of a cube as wide as they are at a scale of 1, so a long wall is as round as a crate */
    MPROPERTY(EditAnywhere, Tooltip("For a cube with round edges, such as RoundBox: scaling it keeps the width of its edges"))
    bool bKeepRoundEdges = false;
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

    /** How its shadows are cut into cascades and drawn */
    MPROPERTY(EditAnywhere, Category("Shadows"))
    FShadowSettings Shadows;
};

// Light from one point, all around, as from a bare bulb. It fades with the square of the
// distance and ends at its range
struct FPointLightComponent final
{
    /** How bright it is, in candela: about 70 for a 60 W bulb, 2000 for a street lamp */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cd"))
    float Intensity = 100.0f;

    /** Its color */
    MPROPERTY(EditAnywhere)
    FColor Color = FColor::White();

    /** How far it reaches, in centimeters; 0 to end where it falls to 1 lux */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("Where its light ends. 0 ends it where it falls to 1 lux: 10 m for 100 cd. A shorter range costs less to draw"))
    float Range = 0.0f;
};

// Light from one point in a cone, as from a flashlight or a stage lamp. It shines along the
// entity's forward axis, full inside the inner cone and fading to nothing at the outer one
struct FSpotLightComponent final
{
    /** How bright it is along its axis, in candela */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cd"))
    float Intensity = 100.0f;

    /** Its color */
    MPROPERTY(EditAnywhere)
    FColor Color = FColor::White();

    /** How far it reaches, in centimeters; 0 to end where it falls to 1 lux */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("Where its light ends. 0 ends it where it falls to 1 lux: 10 m for 100 cd. A shorter range costs less to draw"))
    float Range = 0.0f;

    /** The angle from its axis inside which it shines fully, in degrees */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(89.0f), Units("\xC2\xB0"))
    float InnerConeAngle = 20.0f;

    /** The angle from its axis where its light ends, in degrees */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(89.0f), Units("\xC2\xB0"))
    float OuterConeAngle = 30.0f;
};

// Light from the whole sky above, and from the ground below, which the sun and the sky light.
// A scene has one; of several, the brightest lights it
struct FSkyLightComponent final
{
    /** How bright the sky is, in nits: about 5000 for a clear day, 0.001 for a night with no moon */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float Luminance = 5000.0f;

    /** Its color */
    MPROPERTY(EditAnywhere)
    FColor Color = FColor::FromHex(0xBBD4FF);

    /** The ground's color: how much of the sun's and the sky's light it sends back up */
    MPROPERTY(EditAnywhere, Tooltip("How much light the ground reflects; regolith about 12%, grass 20%, fresh snow 80%. Alpha is ignored"))
    FColor GroundColor = FColor::FromHex(0x6C6C6C);
};

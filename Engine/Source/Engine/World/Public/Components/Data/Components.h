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

// Where an entity is: gameplay writes Local; the world computes World each step
struct FTransformComponent final
{
    /** Relative to the parent, or to the world without one */
    MPROPERTY(EditAnywhere)
    FTransform Local;

    /** While bMounted, a place in the parent's space that Local is relative to, such as that of a bone. What finds the place writes both */
    FTransform Mount;
    bool bMounted = false;

    /** In the world, after the last step. Read it; the world writes it */
    FTransform World;

    /** In the world, one step earlier, for blending between steps */
    FTransform PreviousWorld;

    /** The transform pass that computed World, so each transform is computed once */
    uint64 Pass = 0;

    /** True once World has been computed */
    bool bHasWorld = false;

    /** Set after a long move, such as through a portal, so the next update does not blend */
    bool bTeleport = false;

    /** True when World was last computed for a teleport of the entity or a parent */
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

// Marks a switched-off entity: not drawn with its children
struct FEntityInactiveComponent final
{
};

// Marks an entity a subsystem or tool made and owns, such as a terrain chunk
struct FGeneratedComponent final
{
    /** Which of its maker's pieces it is, such as a terrain chunk number */
    uint64 Key = 0;
};

// A scene's settings, held by one entity: 2D plane, background color and notes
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

    /** How far in centimeters the camera may go from the world origin before the origin moves */
    MPROPERTY(EditAnywhere, Category("Large Worlds"), ClampMin(0), Tooltip("When the view camera goes this far from the origin, in centimeters, the origin moves to it, so locations stay precise; 0 never moves it"))
    float OriginShiftDistance = 0.0f;

    /** Notes about the scene */
    MPROPERTY(EditAnywhere, Tooltip("Notes about the scene, for people"))
    FString Notes;
};

// Marks an entity of a prefab instance: prefab, source place and instance root
struct MSTRUCT() FPrefabLinkComponent final
{
    /** The prefab asset, or a scene placed as an instance */
    FAssetId Prefab;

    /** Where in the prefab the entity comes from: empty for the root, else ids joined by _ */
    FString Path;

    /** The id of the instance's root */
    FEntityId Root;

    [[nodiscard]] bool operator==(const FPrefabLinkComponent& Other) const = default;
};

// What an entity's object file says that the scene cannot use because its prefab is unreadable
struct FUnreadObjectComponent final
{
    /** For an instance's root, the text of its object file; else empty */
    FString Object;

    /** True when the instance's prefab could not be read, so the instance is only its root */
    bool bPrefabMissing = false;

    /** The id of the parent that the file names and the scene does not have; invalid when it has it */
    FEntityId Parent;

    [[nodiscard]] bool operator==(const FUnreadObjectComponent& Other) const = default;
};

// The Outliner folder of an entity, such as "Enemies"
struct FEntityFolderComponent final
{
    /** The folder */
    FString Folder;
};

// Places an entity under another so it moves with its parent
struct FParentComponent final
{
    /** The parent */
    MEntity Parent;
};

// A picture drawn flat on the scene's plane at the entity's world transform
struct FSpriteComponent final
{
    /** The texture, an asset id */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture))
    FAssetId Texture;

    /** The piece of the texture that it shows, by name; empty for the whole texture */
    MPROPERTY(EditAnywhere, Options("SpritePieces"), Tooltip("The piece of the texture that it shows. Open the texture to cut it into pieces"))
    FString Piece;

    /** The size in centimeters: X is texture width, Y is texture height */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    FVector2 Size = FVector2(100.0f, 100.0f);

    /** True when a piece sets the size: its pixels times the Size of a Pixel of the texture. So a flipbook keeps its shape when its frames differ */
    MPROPERTY(EditAnywhere, DisplayName("Size From Piece"),
        Tooltip("The size follows the piece that it shows, by the Size of a Pixel of the texture. A sprite of a whole texture keeps its Size"))
    bool bSizeFromPiece = false;

    /** Moves the picture away from the entity, in centimeters: X to the right and Y up */
    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("Moves the picture away from the entity: X to the right and Y up"))
    FVector2 Offset;

    /** True to show the picture the other way around, left to right, around the pivot of its piece */
    MPROPERTY(EditAnywhere, Tooltip("Shows the picture the other way around, left to right, around the pivot of its piece"))
    bool bMirror = false;

    /** Multiplies the texture's colors */
    MPROPERTY(EditAnywhere)
    FColor Tint = FColor::White();

    /** Sprites with a higher draw order are drawn on top */
    MPROPERTY(EditAnywhere)
    int32 DrawOrder = 0;

    /** True to draw it as one with the sprite of its parent. DrawOrder then counts only among them: the parent is 0 */
    MPROPERTY(EditAnywhere,
        Tooltip("Draws it as one with the sprite of its parent, such as a weapon in a hand. Draw Order then counts only among them: below 0 is behind the parent"))
    bool bWithParent = false;

    /** False to hide the sprite without removing it */
    MPROPERTY(EditAnywhere)
    bool bVisible = true;
};

// What the player sees: the engine draws from the active camera with top priority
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

    /** Flat for 2D or with perspective for 3D */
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

    /** The share of light spread around bright light as in a real lens; 0 for none */
    MPROPERTY(EditAnywhere, Category("Bloom"), ClampMin(0.0f), ClampMax(1.0f))
    float BloomIntensity = 0.04f;
};

// A 3D model drawn at the entity's world transform
struct FStaticMeshComponent final
{
    /** The mesh, an asset id */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Mesh))
    FAssetId Mesh;

    /** Empty draws the mesh's body; else the name of a part, such as PART_Dish */
    MPROPERTY(EditAnywhere, MeshPartOf("Mesh"), Tooltip("Empty draws the mesh's body; the name of a part (a PART_ node) draws only that piece, moved by this entity"))
    FString Part;

    /** The material of its whole surface, in place of the mesh's own ones; empty for those */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Material),
        Tooltip("The material of its whole surface. Empty draws the materials that the mesh comes with"))
    FAssetId Material;

    /** Multiplies the base color of its materials; its alpha is not used */
    MPROPERTY(EditAnywhere, Tooltip("Multiplies the base color of its materials. Only red, green and blue count"))
    FColor Tint = FColor::White();

    /** Multiplies the light its glowing materials emit, so a lamp can outshine sunlit paint */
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

    /** True to keep a cube's round edges as wide as at scale 1 */
    MPROPERTY(EditAnywhere, Tooltip("For a cube with round edges, such as RoundBox: scaling it keeps the width of its edges"))
    bool bKeepRoundEdges = false;
};

// Far-away light from one direction, as sunlight does
struct FDirectionalLightComponent final
{
    /** How much light falls on a surface facing it, in lux */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float Illuminance = 100000.0f;

    /** Its color */
    MPROPERTY(EditAnywhere)
    FColor Color = FColor::White();

    /** True to cast shadows */
    MPROPERTY(EditAnywhere, Category("Shadows"))
    bool bCastShadows = true;

    /** How its shadows are drawn */
    MPROPERTY(EditAnywhere, Category("Shadows"))
    FShadowSettings Shadows;
};

// Light from one point in all directions, as from a bare bulb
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

// Cone light from one point, as from a flashlight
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

// Light from the whole sky above and the ground below; a scene uses one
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

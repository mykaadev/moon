#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"
#include "Physics3D/Types/Physics3DTypes.h"

// The shape a 3D body touches with; alone it is a static body, a sensor only notices
struct MSTRUCT(DisplayName("Collider 3D")) CCollider3DComponent final
{
    /** The shape */
    MPROPERTY(EditAnywhere)
    ECollider3DShape Shape = ECollider3DShape::Sphere;

    /** The radius of a sphere or a capsule, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), Units("cm"), EditCondition("Shape == Sphere | Capsule"))
    float Radius = 50.0f;

    /** The height of a capsule from end to end, along the entity's up axis, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), Units("cm"), EditCondition("Shape == Capsule"))
    float Height = 200.0f;

    /** The box size along forward, right and up in centimeters; a height field uses X and Y */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), Units("cm"), EditCondition("Shape == Box | HeightField"))
    FVector Size = FVector(100.0f, 100.0f, 100.0f);

    /** Where the shape's center is from the entity, in centimeters; a mesh sits where its art is */
    MPROPERTY(EditAnywhere, Units("cm"), EditCondition("Shape == Sphere | Box | Capsule | HeightField"))
    FVector Offset;

    /** The mesh whose collision the shape is, an asset id; none for the entity's Static Mesh */
    MPROPERTY(
        EditAnywhere, AssetType(FAssetsAssetTypes::Mesh), EditCondition("Shape == Mesh"), Tooltip("Empty for the entity's Static Mesh"))
    FAssetId Mesh;

    /** The 16-bit grayscale image of a height field, whose top row lies along the back edge */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture), EditCondition("Shape == HeightField"),
        Tooltip("16-bit grayscale PNG. Its top row is the back edge (-X), its left column the right edge (+Y)"))
    FAssetId HeightMap;

    /** The heights that black and white stand for in a height field, from the entity, in centimeters */
    MPROPERTY(EditAnywhere, Units("cm"), EditCondition("Shape == HeightField"),
        Tooltip("The heights of black (X) and white (Y), from the entity"))
    FVector2 HeightRange = FVector2(0.0f, 1000.0f);

    /** How heavy the shape is for its size, in kilograms per cubic meter; water is 1000 */
    MPROPERTY(EditAnywhere, Advanced, Units("kg/m\xC2\xB3"), ClampMin(0.0f))
    float Density = 1000.0f;

    /** How much the shape grips what it slides on: 0 is ice */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f))
    float Friction = 0.6f;

    /** How much speed a bounce keeps: 0 stops dead, 1 keeps it all. Of two shapes, the bouncier wins */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f), ClampMax(1.0f))
    float Restitution = 0.0f;

    /** The layer the shape is on, a name such as "Vehicle": casts and overlaps can leave layers out */
    MPROPERTY(EditAnywhere, Suggestions("Collider3D.Layer"), Tooltip("A name, such as Vehicle. Casts and overlaps can leave a layer out"))
    FString Layer = FString("Default");

    /** True for a sensor, which touches nothing and only notices the bodies inside it */
    MPROPERTY(EditAnywhere, Tooltip("Touches nothing; it only notices the bodies inside it"))
    bool bSensor = false;

    /** True when every value is the same */
    [[nodiscard]] bool operator==(const CCollider3DComponent& Other) const = default;
};

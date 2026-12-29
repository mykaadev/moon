#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Rendering/MaterialGraphs/Types/FMaterialNode.h"
#include "World/Types/FSceneValue.h"

// The nodes that come with the engine

// What the graph says of the surface
struct MSTRUCT(DisplayName("Surface"), Category("Surface"), Tooltip("How the surface looks. A graph has one")) FMaterialSurfaceNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere)
    FColor Color = FColor(200, 200, 200, 255);

    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1), Tooltip("0 for most surfaces, 1 for bare metal"))
    float Metallic = 0.0f;

    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1), Tooltip("0 for a mirror, 1 for chalk"))
    float Roughness = 0.8f;

    MPROPERTY(EditAnywhere, Tooltip("The color of the light that it gives off"))
    FColor Glow = FColor::White();

    MPROPERTY(EditAnywhere, DisplayName("Glow Strength"), ClampMin(0), Units("nits"), Tooltip("How much light it gives off: 0 for none, 200 for a screen, 5000 for a lamp"))
    float GlowStrength = 0.0f;

    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1), Tooltip("How much of the light from all around reaches it: 0 in a deep gap, 1 in the open"))
    float Occlusion = 1.0f;

    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1), Tooltip("A link that ends here cuts holes where it gives less than half. For glass it says how much it hides of what lies behind it"))
    float Opacity = 1.0f;

    MPROPERTY(EditAnywhere, DisplayName("Glass"), Tooltip("Shows what lies behind it, tinted by the color, as much as Opacity says"))
    bool bGlass = false;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// A number
struct MSTRUCT(DisplayName("Number"), Category("Values"), Tooltip("A number. With a name, materials can change it")) FMaterialNumberNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere, Tooltip("With a name, every material that uses the graph can change it. Empty for a value that only the graph has"))
    FString Name;

    MPROPERTY(EditAnywhere)
    float Value = 1.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// A color
struct MSTRUCT(DisplayName("Color"), Category("Values"), Tooltip("A color. With a name, materials can change it")) FMaterialColorNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere, Tooltip("With a name, every material that uses the graph can change it. Empty for a value that only the graph has"))
    FString Name;

    MPROPERTY(EditAnywhere)
    FColor Value = FColor(200, 200, 200, 255);

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// A value of the scene
struct MSTRUCT(DisplayName("Scene Value"), Category("Values"), Tooltip("A value that the scene has once for all its materials, such as how wet the world is. The World Settings and the code of the game give it")) FMaterialSceneValueNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere, Tooltip("The name that the value has among the Scene Values of the World Settings"))
    FString Name;

    MPROPERTY(EditAnywhere)
    ESceneValueKind Kind = ESceneValueKind::Number;

    MPROPERTY(EditAnywhere, DisplayName("Otherwise"), EditCondition("Kind == Number"), Tooltip("What it gives in a scene without the value"))
    float ElseNumber = 0.0f;

    MPROPERTY(EditAnywhere, DisplayName("Otherwise"), EditCondition("Kind == Color"), Tooltip("What it gives in a scene without the value"))
    FColor ElseColor = FColor::White();

    MPROPERTY(EditAnywhere, DisplayName("Otherwise"), EditCondition("Kind == Vector"), Tooltip("What it gives in a scene without the value"))
    FVector ElseVector;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// What an image shows
struct MSTRUCT(DisplayName("Image"), Category("Values"), Tooltip("What an image shows at a place")) FMaterialImageNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere, Tooltip("With a name, every material that uses the graph can change it. Empty for a value that only the graph has"))
    FString Name;

    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture))
    FAssetId Image;

    MPROPERTY(EditAnywhere, DisplayName("Holds Numbers"), Tooltip("On for an image that holds numbers, such as a roughness or a mask. Off for one that people look at"))
    bool bNumbers = false;

    MPROPERTY(EditAnywhere, Tooltip("How many times it repeats"))
    float Tiling = 1.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// The bumps that a normal map holds
struct MSTRUCT(DisplayName("Normal Image"), Category("Values"), Tooltip("The bumps of a surface, from a normal map")) FMaterialNormalImageNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere, Tooltip("With a name, every material that uses the graph can change it. Empty for a value that only the graph has"))
    FString Name;

    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture))
    FAssetId Image;

    MPROPERTY(EditAnywhere, Tooltip("1 as painted, 0 flat"))
    float Strength = 1.0f;

    MPROPERTY(EditAnywhere, Tooltip("How many times it repeats"))
    float Tiling = 1.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// Where a point lies on the texture of its mesh
struct MSTRUCT(DisplayName("Texture Place"), Category("Places"), Tooltip("A place on the texture of the mesh")) FMaterialTexturePlaceNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere, Tooltip("How many times it repeats across and down"))
    FVector2 Tiling = FVector2(1.0f, 1.0f);

    MPROPERTY(EditAnywhere, Tooltip("How far it is moved. A Time that goes in here makes it flow"))
    FVector2 Offset;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// Where a point lies in the world
struct MSTRUCT(DisplayName("World Place"), Category("Places"), Tooltip("A place in the world, in centimeters")) FMaterialWorldPlaceNode final : public FMaterialNode
{
    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// The way that the surface faces
struct MSTRUCT(DisplayName("Facing"), Category("Places"), Tooltip("The way that the surface faces in the world. Z is 1 where it faces up")) FMaterialFacingNode final : public FMaterialNode
{
    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// How far away the eye is
struct MSTRUCT(DisplayName("Distance to the Eye"), Category("Places"), Tooltip("How far away the eye is, in centimeters")) FMaterialDistanceNode final : public FMaterialNode
{
    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// The seconds that the world has run
struct MSTRUCT(DisplayName("Time"), Category("Places"), Tooltip("The seconds that the world has run")) FMaterialTimeNode final : public FMaterialNode
{
    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// Adds two values
struct MSTRUCT(DisplayName("Add"), Category("Math"), Tooltip("First plus Second")) FMaterialAddNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere)
    float First = 0.0f;

    MPROPERTY(EditAnywhere)
    float Second = 0.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// Takes one value away from another
struct MSTRUCT(DisplayName("Subtract"), Category("Math"), Tooltip("First minus Second")) FMaterialSubtractNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere)
    float First = 0.0f;

    MPROPERTY(EditAnywhere)
    float Second = 0.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// Multiplies two values
struct MSTRUCT(DisplayName("Multiply"), Category("Math"), Tooltip("First times Second. A color times a color tints it")) FMaterialMultiplyNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere)
    float First = 1.0f;

    MPROPERTY(EditAnywhere)
    float Second = 1.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// Divides a value by another
struct MSTRUCT(DisplayName("Divide"), Category("Math"), Tooltip("First over Second; 0 where Second is 0")) FMaterialDivideNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere)
    float First = 1.0f;

    MPROPERTY(EditAnywhere)
    float Second = 1.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// Raises a value to a power
struct MSTRUCT(DisplayName("Power"), Category("Math"), Tooltip("Value to the power of Exponent. A higher one keeps only what is bright")) FMaterialPowerNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere)
    float Value = 1.0f;

    MPROPERTY(EditAnywhere)
    float Exponent = 2.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// Goes from one value to another
struct MSTRUCT(DisplayName("Mix"), Category("Math"), Tooltip("From First to Second: 0 gives the first, 1 the second, and 0.5 half of each")) FMaterialMixNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere)
    float First = 0.0f;

    MPROPERTY(EditAnywhere)
    float Second = 1.0f;

    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1))
    float Share = 0.5f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// Keeps a value between two others
struct MSTRUCT(DisplayName("Clamp"), Category("Math"), Tooltip("Keeps a value between Least and Most")) FMaterialClampNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere)
    float Value = 0.0f;

    MPROPERTY(EditAnywhere)
    float Least = 0.0f;

    MPROPERTY(EditAnywhere)
    float Most = 1.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// Turns a value around
struct MSTRUCT(DisplayName("One Minus"), Category("Math"), Tooltip("1 becomes 0, and 0 becomes 1")) FMaterialOneMinusNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere)
    float Value = 0.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// A wave
struct MSTRUCT(DisplayName("Sine"), Category("Math"), Tooltip("Goes up and down between -1 and 1, once for each 1 that Value grows")) FMaterialSineNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere)
    float Value = 0.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// Moves a value from one range into another
struct MSTRUCT(DisplayName("Remap"), Category("Math"), Tooltip("What is between From Low and From High becomes the same part between To Low and To High")) FMaterialRemapNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere)
    float Value = 0.0f;

    MPROPERTY(EditAnywhere, DisplayName("From Low"))
    float FromLow = 0.0f;

    MPROPERTY(EditAnywhere, DisplayName("From High"))
    float FromHigh = 1.0f;

    MPROPERTY(EditAnywhere, DisplayName("To Low"))
    float ToLow = 0.0f;

    MPROPERTY(EditAnywhere, DisplayName("To High"))
    float ToHigh = 1.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// A soft edge between two values
struct MSTRUCT(DisplayName("Step"), Category("Math"), Tooltip("0 below From, 1 above To, and soft between them")) FMaterialStepNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere)
    float Value = 0.0f;

    MPROPERTY(EditAnywhere)
    float From = 0.4f;

    MPROPERTY(EditAnywhere)
    float To = 0.6f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// The numbers of a value, one by one
struct MSTRUCT(DisplayName("Split"), Category("Math"), Tooltip("Each number of a place, a way or a color on its own")) FMaterialSplitNode final : public FMaterialNode
{
    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// Makes one value of several numbers
struct MSTRUCT(DisplayName("Join"), Category("Math"), Tooltip("Makes a place, a way or a color out of numbers")) FMaterialJoinNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere)
    float X = 0.0f;

    MPROPERTY(EditAnywhere)
    float Y = 0.0f;

    MPROPERTY(EditAnywhere)
    float Z = 0.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// Soft spots
struct MSTRUCT(DisplayName("Noise"), Category("Patterns"), Tooltip("Soft spots from 0 to 1, such as dirt, rust or clouds. Without a Place they lie in the world")) FMaterialNoiseNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere, ClampMin(0.001), Tooltip("How large the spots are: in centimeters for a place in the world, in parts of the texture for one on it"))
    float Size = 100.0f;

    MPROPERTY(EditAnywhere, ClampMin(1), ClampMax(8), Tooltip("How many layers of smaller spots it has. Each one costs as much as the first"))
    int32 Detail = 3;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// Grows toward the edges of what the eye sees
struct MSTRUCT(DisplayName("Edge Glow"), Category("Patterns"), Tooltip("0 where the surface faces the eye, 1 at its edges")) FMaterialEdgeNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere, ClampMin(0.1), Tooltip("How close to the edges it stays"))
    float Power = 3.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// Gives a value a name, by which any other place of the graph reads it
struct MSTRUCT(DisplayName("Set Value"), Category("Named Values"), Tooltip("Keeps a value under a name. Get Value reads it anywhere in the graph, without a link")) FMaterialSetValueNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere, Tooltip("The name that Get Value asks for. Each one is there once"))
    FString Name = "Value";

    MPROPERTY(EditAnywhere)
    float Value = 0.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// Reads a value that has a name
struct MSTRUCT(DisplayName("Get Value"), Category("Named Values"), Tooltip("Reads what Set Value keeps under the same name")) FMaterialGetValueNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere, Tooltip("The name that a Set Value of this graph has"))
    FString Name = "Value";

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

// How many numbers a piece of shader code gives
enum class EMaterialCodeResult : uint8
{
    Number,
    Two,
    Color,
};

// Shader code that a person writes
struct MSTRUCT(DisplayName("Code"), Category("Math"), Tooltip("Shader code of your own, in Slang")) FMaterialCodeNode final : public FMaterialNode
{
    MPROPERTY(EditAnywhere, Tooltip("What it does, for its title"))
    FString Name;

    MPROPERTY(EditAnywhere, MultiLine, Tooltip("One value, such as A * 2, or lines that end with a return. It can use its inputs by their names, and At, the point of the surface"))
    FString Code = "A * B";

    MPROPERTY(EditAnywhere, Tooltip("The names of its inputs. One without a link is 0"))
    TArray<FString> Inputs = TArray<FString>({FString("A"), FString("B")});

    MPROPERTY(EditAnywhere, Tooltip("How many numbers it gives"))
    EMaterialCodeResult Result = EMaterialCodeResult::Color;

    void Describe(FGraphNodeDesc& Out) const override;
    void Write(MMaterialWriter& Writer) const override;
};

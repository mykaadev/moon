#pragma once

#include "Assets/Materials/Types/FMaterialValue.h"
#include "Core/CoreMinimal.h"
#include "Rendering/Types/RenderingTypes.h"
#include "World/Graphs/Types/GraphKindTypes.h"

// A piece of shader code that gives one to four numbers
struct FMaterialTerm final
{
    /** Constructor */
    FMaterialTerm() = default;

    /** Constructor */
    FMaterialTerm(FString InCode, int32 InWidth)
        : Code(MoveTemp(InCode)), Width(InWidth)
    {
    }

    /** The code, such as "V3.rgb" */
    FString Code = "0.0";

    /** How many numbers it gives */
    int32 Width = 1;
};

// A place on an image as shader code: the place, and how far it is one pixel to the right and one down
struct FMaterialPlace final
{
    FString Place;
    FString AcrossX;
    FString AcrossY;
};

// A number, a color or an image that lies beside a material and not in the code, so that it changes without a new shader
struct FMaterialSlot final
{
    /** The name that materials change it by; empty when only the graph does */
    FString Name;

    EMaterialValueKind Kind = EMaterialValueKind::Number;

    /** The first of its places among the numbers */
    int32 Place = 0;

    /** For an image: the one that the graph has, and what the code reads from it */
    FAssetId Image;
    EMaterialImage Read = EMaterialImage::Color;
};

// What a graph becomes
struct FMaterialCode final
{
    /** The shader. Two graphs that differ in numbers alone have the same */
    FString Text;

    /** The numbers beside a material, as the graph has them */
    TArray<float> Numbers;

    /** What the numbers are */
    TArray<FMaterialSlot> Slots;

    /** What is wrong with the graph. One with problems is not drawn */
    TArray<FGraphProblem> Problems;
};

// The graph that a material is made of, as the renderer takes it
struct FMaterialGraphUse final
{
    /** The shader, which is ready; null for a material without a graph */
    TSharedPtr<class MMaterialShader> Shader;

    /** What the graph became */
    const FMaterialCode* Code = nullptr;

    /** What the material changes of it */
    TArrayView<const FMaterialValue> Values;
};

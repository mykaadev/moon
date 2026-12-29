#pragma once

#include "Assets/Materials/Types/FMaterialValue.h"
#include "Assets/Materials/Types/MaterialsTypes.h"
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
    /** What the graph has. Materials change it by its name; without one only the graph does */
    FMaterialValue Value;

    /** The first of its places among the numbers */
    int32 Place = 0;

    /** What the code reads from an image */
    EMaterialImage Read = EMaterialImage::Color;

    /** The scene value whose place on the GPU is here; empty for anything else */
    FString SceneValue;

    [[nodiscard]] bool operator==(const FMaterialSlot& Other) const = default;
};

// What a graph becomes
struct FMaterialCode final
{
    /** The shader. Two graphs that differ in numbers alone have the same */
    FString Text;

    /** Solid or glass */
    EMaterialKind Kind = EMaterialKind::Solid;

    /** Whether a solid surface has holes, and whether these change with the time or the eye */
    bool bHoles = false;
    bool bHolesMove = false;

    /** The names of the scene values that the holes follow */
    TArray<FString> HoleValues;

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

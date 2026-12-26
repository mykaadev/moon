#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/RenderingTypes.h"
#include "World/Types/FEntity.h"

// A pass that a module adds after the tonemap: a full-screen shader that reads the picture and writes it again
struct FPostProcessDesc final
{
    /** The name that finds it, unique among every module's */
    FName Name;

    /** The name in GPU debuggers and messages */
    FString Label;

    /** The shader file's name without extension, as in its module's Shaders folder */
    FString Shader;

    /** The shader's SPIR-V, built into the program from Shaders/<Shader>.spv.h; it must outlive the renderer */
    TArrayView<const uint32> Spirv;

    /** The fragment entry point; the vertex entry point is VertexMain */
    FString Fragment = "FragmentMain";

    /** Where it runs among the others: lower first, equal ones in the order they registered */
    int32 Order = 0;

    /** Whether its shader reads the scene's depth; without it HasScene is false there and nothing is prepared */
    bool bReadsDepth = false;

    /**
     * Whether it runs for the view of Camera in World this frame, and with what: fills Out with what the shader
     * reads after FPostProcessInput. Called once a frame, before drawing, for a world with a camera
     */
    TFunction<bool(class MWorld& World, FEntity Camera, FPostProcessParameters& Out)> Gather;
};

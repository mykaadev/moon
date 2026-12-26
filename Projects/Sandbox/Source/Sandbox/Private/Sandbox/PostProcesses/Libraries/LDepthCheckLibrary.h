#pragma once

#include "Core/CoreMinimal.h"

// Two post processes that test how post processes read the scene's depth: one checks every place it gets against surfaces
// it knows, and one that did not ask for depth checks that it gets none
class LDepthCheckLibrary final
{
public: // Functions
    LDepthCheckLibrary() = delete;

    /** Adds the passes to PostProcesses */
    static void Register(class MPostProcessRegistry& PostProcesses);

private:
    /** What the shader checks for Camera, or nothing without a CDepthCheckComponent */
    [[nodiscard]] static TOptional<struct FDepthCheckParameters> GetParameters(class FEntity Camera);
};

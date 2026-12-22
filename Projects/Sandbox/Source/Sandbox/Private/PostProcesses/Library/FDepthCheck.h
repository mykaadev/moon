#pragma once

#include "CoreMinimal.h"

// Two post processes that test how post processes read the scene's depth: one checks every place it gets against surfaces
// it knows, and one that did not ask for depth checks that it gets none
class FDepthCheck final
{
public: // Functions
    FDepthCheck() = delete;

    /** Adds the passes to PostProcesses */
    static void Register(class MPostProcesses& PostProcesses);

private:
    /** What the shader checks for Camera, or nothing without an FDepthCheckComponent */
    [[nodiscard]] static TOptional<struct FDepthCheckParameters> GetParameters(class MEntity Camera);
};

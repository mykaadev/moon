#pragma once

#include "Core/CoreMinimal.h"

// A placed mesh that looks for its rules, as FDetailRules::Fits is asked about it
struct FDetailSubject final
{
    /** The mesh, and the material that takes the place of its own ones; null for those */
    const class AStaticMeshAsset* Mesh = nullptr;
    const class AMaterialAsset* Material = nullptr;

    /** True when the wind moves some of it */
    bool bSways = false;

    /** True when it follows a pose, such as a character or a cloth */
    bool bPosed = false;
};

#pragma once

#include "Core/CoreMinimal.h"

// How the editor opens, places and pictures the asset types of the engine, told the same way as any module tells it for its own
class LBuiltInAssetsLibrary final
{
public: // Functions
    LBuiltInAssetsLibrary() = delete;

    /** Adds them to Types */
    static void Register(class MAssetEditorRegistry& Types);
};

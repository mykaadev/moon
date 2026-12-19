#pragma once

#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Scenes/Library/FScene.h"
#include "World/FEntityRef.h"
#include "World/FWorldAssetTypes.h"
#include "World/MSession.h"

// A behavior that turns its entity, which the rock prefab has
class MPrefabTestSpin final : public MBehavior
{
public: // Functions
    void OnFixedUpdate(float FixedDeltaTime) override { Angle += Speed * FixedDeltaTime; }

public: // Variables
    /** Degrees per second */
    MPROPERTY(EditAnywhere)
    float Speed = 90.0f;

    /** What it turns around */
    MPROPERTY(EditAnywhere)
    FEntityRef Around;

    /** A note, which may hold any text */
    MPROPERTY(EditAnywhere)
    FString Note;

    /** How far it has turned */
    float Angle = 0.0f;
};

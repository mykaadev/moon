#pragma once

#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Scenes/Library/FScene.h"
#include "World/FEntityRef.h"
#include "World/FWorldAssetTypes.h"
#include "World/TBehaviorRef.h"

// A component that points at another entity
struct FSceneTestTarget final
{
    MPROPERTY(EditAnywhere)
    FEntityRef Target;

    MPROPERTY(EditAnywhere)
    float Range = 10.0f;
};

// A behavior that turns at a speed, around another entity
class MSceneTestSpinner final : public MBehavior
{
public: // Functions
    void OnFixedUpdate(float FixedDeltaTime) override { Angle += Speed * FixedDeltaTime; }
    void OnValidate() override { ++Validations; }

public: // Variables
    /** Degrees per second */
    MPROPERTY(EditAnywhere)
    float Speed = 90.0f;

    /** What it turns around */
    MPROPERTY(EditAnywhere)
    FEntityRef Around;

    /** How far it has turned, which is not saved */
    float Angle = 0.0f;

    /** How many times its values were checked */
    int32 Validations = 0;
};

// A behavior that blinks, and counts its starts
class MSceneTestBlinker final : public MBehavior
{
public: // Functions
    void OnStart() override { ++Starts; }

public: // Variables
    /** Blinks per second */
    MPROPERTY(EditAnywhere)
    float Rate = 1.0f;

    /** How many times OnStart ran */
    int32 Starts = 0;
};

// A behavior that points at another entity's spinner
class MSceneTestTurret final : public MBehavior
{
public: // Variables
    /** The spinner it follows */
    MPROPERTY(EditAnywhere)
    TBehaviorRef<MSceneTestSpinner> Follows;
};

#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Data/SandboxSteps.h"
#include "World/MBehavior.h"

// Runs the steps of a graph on its entity, one after the other, from Start
class MStepPlayer final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnStart() override;
    void OnUpdate(float DeltaTime) override;
    //~ End MBehavior

private: // Variables
    /** The graph with the steps */
    MPROPERTY(EditAnywhere, AssetType("SandboxSteps"))
    FAssetId Steps;

    /** The step that runs now and what the steps before it gave; no step once they are done */
    FSandboxStepRun Run;
};

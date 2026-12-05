#pragma once

#include "CoreMinimal.h"
#include "World/MSubsystem.h"

// Plays the flipbooks of a world: each frame, every entity with a Flipbook and a Sprite shows the
// frame due on its sprite. A world that has a Flipbook has one; it runs in game time, so
// flipbooks pause with the world and follow its time scale
class MFlipbooks final : public MSubsystem
{
public: // Functions
    /** Registers the Flipbook component with Types */
    static void RegisterComponents(class MComponentRegistry& Types);

    /** Registers the subsystem with Types, which worlds make with their first Flipbook, playing the flipbooks of Assets */
    static void RegisterSubsystem(class MComponentRegistry& Types, class MAssetManager& InAssets);

    /** Flipbooks of InAssets */
    explicit MFlipbooks(class MAssetManager& InAssets);

    /** Moves each flipbook on by DeltaTime and sets its sprite's frame */
    void OnUpdate(MWorld& World, float DeltaTime) override;

private:
    /** Sets the sprite of each flipbook to the frame due now */
    static void ShowFrames(MWorld& World, class MAssetManager& Assets);

private: // Variables
    /** Where the flipbooks are read from */
    class MAssetManager& Assets;
};

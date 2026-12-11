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

    /** Registers the subsystem with Types, which worlds make with their first Flipbook */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the session's flipbook library, which it plays the flipbooks of; without one, it plays none */
    void Initialize(class MSession& Session) override;

    /** Moves each flipbook on by DeltaTime and sets its sprite's frame */
    void OnUpdate(MWorld& World, float DeltaTime) override;

private:
    /** Sets the sprite of each flipbook to the frame due now */
    static void ShowFrames(MWorld& World, class MFlipbookLibrary& Library);

private: // Variables
    /** Where the flipbooks are read from; null when the session has none, which leaves the sprites as they are */
    class MFlipbookLibrary* Library = nullptr;
};

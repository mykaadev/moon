#pragma once

#include "Core/CoreMinimal.h"
#include "World/Subsystems/SSubsystem.h"
#include "World/Types/FEntity.h"

// Plays the flipbooks of a world, showing each entity's due frame on its sprite in game time
class SFlipbooksSubsystem final : public SSubsystem
{
public: // Functions
    /** Registers the subsystem with Types, which worlds make with their first Flipbook */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the session's flipbook library and plays its flipbooks; without one, plays none */
    void Initialize(class MSession& Session) override;

    /** Moves each flipbook on by DeltaTime and sets its sprite's frame */
    void OnUpdate(MWorld& World, float DeltaTime) override;

private:
    /** Fires the events of the frames that started while the flipbooks moved on by DeltaTime */
    void FireEvents(MWorld& World, float DeltaTime);

    /** Sets the sprite of each flipbook to the frame due now */
    static void ShowFrames(MWorld& World, class SFlipbookLibrarySubsystem& Library);

private: // Types
    /** An event that waits until every flipbook moved on */
    struct FWaitingEvent final
    {
        /** The entity that plays */
        FEntity Entity;

        /** The frame's event */
        FString Name;
    };

private: // Variables
    /** Where the flipbooks are read from; null when the session has none */
    class SFlipbookLibrarySubsystem* Library = nullptr;

    /** The events of this step, kept to reuse its memory */
    TArray<FWaitingEvent> Waiting;
};

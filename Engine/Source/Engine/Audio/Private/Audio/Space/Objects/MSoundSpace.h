#pragma once

#include "Audio/Types/AudioTypes.h"
#include "Core/CoreMinimal.h"
#include "World/Solids/Interfaces/ISolids.h"

// How the solid things of a world change what is heard. A few lines per frame look around the listener: they find how large and how
// closed the place is, its walls and what is far away. A few more look at one sound after the other: what is between it and the ears,
// which open door it comes through, and which walls throw it back. The same lines run on the plane of a 2D scene
class MSoundSpace final
{
public: // Types
    /** A sound with a place, and what the space does to it */
    struct FSound final
    {
        /** Where it is, whose it is, whose own colliders do not count, and how far it carries */
        FVector Place;
        FEntity Entity;
        FSoundReach Reach;

        /** How it comes to the ears */
        FSoundPath Path;

        /** Where Path goes to, softly */
        float Open = 1.0f;
        float Cutoff = HighestTone;

        /** A place from which both the listener and the sound can be seen, such as an open door */
        TOptional<FVector> Corner;

        /** The next place around the listener to try as a corner */
        int32 NextWay = 0;

        /** True once it was looked at */
        bool bKnown = false;
    };

    /** What a line from the listener met */
    struct FWay final
    {
        /** Where it goes, of length 1 */
        FVector Way;

        /** What it met, and how much of a sound that swallows; at the end of the line when it met nothing */
        FVector Point;
        FVector Normal;
        float Absorbs = 1.0f;
        bool bHits = false;
    };

public: // Functions
    /** Looks from Listener, whose own entity is Hearer, with about Rays lines, then brings Sounds up to date */
    void Update(class MWorld& World, const FSoundListener& Listener, FEntity Hearer, const struct FSoundSettings& Settings, int32 Rays,
        TArrayView<FSound* const> Sounds, float DeltaTime);

    /** How the place around the listener rings */
    [[nodiscard]] const FSoundRoom& GetRoom() const { return Room; }

    /** What the lines around the listener met */
    [[nodiscard]] const TArray<FWay>& GetWays() const { return Ways; }

    /** Forgets everything, such as after a jump of the world */
    void Reset() { Ways.Clear(); }

private: // Types
    /** A wall near the listener */
    struct FWall final
    {
        FVector Point;
        FVector Normal;
        float Absorbs = 0.0f;
    };

private: // Functions
    /** Place on the plane of a 2D scene; Place itself in a 3D scene */
    [[nodiscard]] FVector Flatten(const FVector& Place) const;

    /** The first thing on the way From to To that counts, which Mine and the listener's own entity do not */
    [[nodiscard]] TOptional<FSolidHit> Find(const FVector& From, const FVector& To, FEntity Mine) const;

    /** True when nothing is between From and To */
    [[nodiscard]] bool IsClear(const FVector& From, const FVector& To, FEntity Mine) const { return !Find(From, To, Mine).IsSet(); }

    /** What the wall of Entity does to sounds */
    [[nodiscard]] struct CSoundSurfaceComponent GetSurface(FEntity Entity) const;

    /** Sends the next Count lines around the listener */
    void LookAround(int32 Count);

    /** Finds the room, its walls and the echoes from what the lines met */
    void Understand(float DeltaTime);

    /** Brings one sound up to date */
    void LookAt(FSound& Sound);

    /** Finds a way for Sound around what is between it and the ears; bNew looks at more places */
    void FindCorner(FSound& Sound, const FVector& From, bool bNew) const;

    /** Finds which walls throw Sound back */
    void FindBounces(FSound& Sound, const FVector& From) const;

public: // Variables
    /** Tones above this are not heard, so none are lost */
    static constexpr float HighestTone = 20000.0f;

    /** How far it looks around, in centimeters */
    static constexpr float Sight = 20000.0f;

private: // Variables
    /** How many ways it looks */
    static constexpr int32 WayCount = 64;

    /** The world of this update, and how many lines were asked for in it */
    const ISolids* Solids = nullptr;
    const struct FSoundSettings* Settings = nullptr;
    mutable int32 Asked = 0;

    /** The listener, and the ears on the plane of a 2D scene */
    FSoundListener Listener;
    FEntity Hearer;
    FVector Ears;

    /** What the lines around the listener met, and which is next */
    TArray<FWay> Ways;
    int32 NextWay = 0;

    /** The walls near the listener */
    TArray<FWall> Walls;

    /** How it rings here */
    FSoundRoom Room;

    /** The sound that is next */
    int32 NextSound = 0;
};

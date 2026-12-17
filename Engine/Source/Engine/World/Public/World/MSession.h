#pragma once

#include "CoreMinimal.h"
#include "World/Data/FSubsystemEntry.h"
#include "World/MSubsystem.h"
#include "World/WorldTypes.h"

// The subsystems that live across the whole session, and the program's own objects they find.
// Every world that the application steps runs them, in their tick group, before the world's own
// subsystems and behaviors; one with a frame phase runs in that phase of every frame instead. They
// keep their state when a world ends. The program seeds its own objects, such as the jobs, then
// starts the session, which makes the registered session subsystems and initializes them all:
//
//     Session.Seed(Jobs);
//     Session.Start(Types);
//     MAudio& Audio = Session.GetSubsystem<MAudio>();
//     Session.RunPhase(EFramePhase::AfterWorld, DeltaTime);
class MSession final
{
public: // Functions
    /** An empty session that has not started */
    MSession() = default;

    /** Stops the session */
    ~MSession();

    MSession(const MSession&) = delete;
    MSession& operator=(const MSession&) = delete;

    /** Adds Object, which the program owns and which outlives the session, so subsystems find it with GetSubsystem; one of each type. A const one is found only as const */
    template <typename ObjectType>
    void Seed(ObjectType& Object);

    /** Makes each session subsystem registered with Types that it lacks, then initializes every subsystem, in their order */
    void Start(const class MComponentRegistry& Types);

    /** Initializes only the subsystems added so far, in their order, for a tool that runs a few of them */
    void Start();

    /** Deinitializes every subsystem, in reverse order, then destroys them; the worlds that ran them must be gone */
    void Stop();

    /** True between Start and Stop */
    [[nodiscard]] bool IsStarted() const { return bStarted; }

    /** Adds the session subsystem SubsystemType to Group, made with Arguments; there is one of each type. It initializes at once when the session started */
    template <typename SubsystemType, typename... ArgumentTypes>
    SubsystemType& AddSubsystem(ETickGroup Group, ArgumentTypes&&... Arguments);

    /** Adds the session subsystem SubsystemType, run in Phase of every frame, made with Arguments; there is one of each type. It initializes at once when the session started */
    template <typename SubsystemType, typename... ArgumentTypes>
    SubsystemType& AddSubsystem(EFramePhase Phase, ArgumentTypes&&... Arguments);

    /** The subsystem or seeded object of ObjectType; a check failure when there is none */
    template <typename ObjectType>
    [[nodiscard]] ObjectType& GetSubsystem() const;

    /** The subsystem or seeded object of ObjectType, or null */
    template <typename ObjectType>
    [[nodiscard]] ObjectType* FindSubsystem() const;

    /** Runs OnFrame with DeltaTime, real time, on each subsystem of Phase, in their order */
    void RunPhase(EFramePhase Phase, float DeltaTime);

    /** Tells each subsystem, through OnPaused, that the game holds or goes on */
    void SetPaused(bool bPaused);

private:
    // Worlds run the session's subsystems
    friend class MWorld;

    /** An object the program owns and seeded, with the key of its type */
    struct FSeededObject final
    {
        /** A key unique to its type */
        const void* Key = nullptr;

        /** The object */
        void* Object = nullptr;

        /** True when it was seeded const, so it is found only as const */
        bool bReadOnly = false;
    };

    /** Marks each subsystem of a tick group that has not started as started and adds it to OutStarting, in the order they were added */
    void TakeUnstarted(TArray<MSubsystem*>& OutStarting);

    /** Makes the subsystem for AddSubsystem, in Phase or else in Group */
    template <typename SubsystemType, typename... ArgumentTypes>
    SubsystemType& AddNewSubsystem(ETickGroup Group, TOptional<EFramePhase> Phase, ArgumentTypes&&... Arguments);

    /** Adds Entry, and initializes its subsystem when the session started */
    void AddEntry(FSubsystemEntry Entry);

    /** The subsystem whose type key is Key, or null */
    [[nodiscard]] MSubsystem* FindSubsystem(const void* Key) const;

    /** The seeded object whose type key is Key, or null; bAsConst false stops the program for an object seeded const */
    [[nodiscard]] void* FindSeeded(const void* Key, bool bAsConst) const;

private: // Variables
    /** The subsystems, in the order they were added */
    TArray<FSubsystemEntry> Subsystems;

    /** The program's objects, in the order they were seeded */
    TArray<FSeededObject> Seeded;

    /** True between Start and Stop */
    bool bStarted = false;
};

template <typename ObjectType>
void MSession::Seed(ObjectType& Object)
{
    using PlainType = TRemoveCVRef<ObjectType>;
    ENGINE_CHECKF(FindSubsystem<const PlainType>() == nullptr, "The session has one object of each type.");
    FSeededObject Seed;
    Seed.Key = &SubsystemTypeKey<PlainType>;
    Seed.Object = const_cast<PlainType*>(&Object);
    Seed.bReadOnly = TIsConst<ObjectType>;
    Seeded.Add(Seed);
}

template <typename SubsystemType, typename... ArgumentTypes>
SubsystemType& MSession::AddSubsystem(ETickGroup Group, ArgumentTypes&&... Arguments)
{
    return AddNewSubsystem<SubsystemType>(Group, {}, Forward<ArgumentTypes>(Arguments)...);
}

template <typename SubsystemType, typename... ArgumentTypes>
SubsystemType& MSession::AddSubsystem(EFramePhase Phase, ArgumentTypes&&... Arguments)
{
    return AddNewSubsystem<SubsystemType>(ETickGroup::PrePhysics, Phase, Forward<ArgumentTypes>(Arguments)...);
}

template <typename SubsystemType, typename... ArgumentTypes>
SubsystemType& MSession::AddNewSubsystem(ETickGroup Group, TOptional<EFramePhase> Phase, ArgumentTypes&&... Arguments)
{
    static_assert(TIsDerivedFrom<SubsystemType, MSubsystem>, "AddSubsystem takes a class that derives from MSubsystem.");
    ENGINE_CHECKF(FindSubsystem<SubsystemType>() == nullptr, "The session has one subsystem of each type.");
    TUniquePtr<SubsystemType> Subsystem = MakeUnique<SubsystemType>(Forward<ArgumentTypes>(Arguments)...);
    SubsystemType& Result = *Subsystem;
    FSubsystemEntry Entry(MoveTemp(Subsystem), &SubsystemTypeKey<SubsystemType>);
    Entry.Group = Group;
    Entry.Phase = Phase;
    AddEntry(MoveTemp(Entry));
    return Result;
}

template <typename ObjectType>
ObjectType& MSession::GetSubsystem() const
{
    ObjectType* const Found = FindSubsystem<ObjectType>();
    ENGINE_CHECKF(Found != nullptr, "The session has no such subsystem or object. Register or seed it before the session starts.");
    return *Found;
}

template <typename ObjectType>
ObjectType* MSession::FindSubsystem() const
{
    using PlainType = TRemoveCVRef<ObjectType>;
    if constexpr (TIsDerivedFrom<PlainType, MSubsystem>)
    {
        if (MSubsystem* const Subsystem = FindSubsystem(&SubsystemTypeKey<PlainType>))
        {
            return static_cast<PlainType*>(Subsystem);
        }
    }
    return static_cast<PlainType*>(FindSeeded(&SubsystemTypeKey<PlainType>, TIsConst<ObjectType>));
}

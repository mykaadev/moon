#pragma once

#include "Core/CoreMinimal.h"

// Keeps what is placed in a world in groups of up to 64 that stand close together, so that whoever looks for some of it can skip
// whole groups. A member is a number and a sphere: what it stands for, only its user knows
class MSceneGroups final
{
public: // Variables
    /** The most members that one group holds */
    static constexpr int32 MostMembers = 64;

public: // Types
    /** What a group has to know of a member */
    struct FMember final
    {
        /** The sphere that it never leaves unless it is set again, relative to the world's origin */
        FVector Center;
        float Radius = 0.0f;

        /** Bits that its user gives a meaning */
        uint32 Kinds = 0;

        [[nodiscard]] bool operator==(const FMember& Other) const = default;
    };

    /** One group, as the GPU reads it */
    struct FGroup final
    {
        /** The sphere around the spheres of all its members */
        FVector Center;
        float Radius = 0.0f;

        /** The radius of its largest member */
        float LargestRadius = 0.0f;

        /** Every bit that one of its members has */
        uint32 Kinds = 0;

        /** How many members it has, and their numbers; 0 for a free group */
        uint32 Count = 0;
        uint32 Unused = 0;
        uint32 Members[MostMembers] = {};
    };

public: // Functions
    MSceneGroups();

    /** Adds the member Number, or changes it. A member that changes its place is kept among those that move from then on, so that
     * it makes no group of still ones larger */
    void Set(int32 Number, const FMember& Member);

    /** Takes the member Number out; nothing happens when there is none */
    void Remove(int32 Number);

    /** Brings the groups up to date with what was set and removed since the last time */
    void Update();

    /** Ends what the last Update changed: the list of changed groups starts empty */
    void FinishChanges();

    /** Every group as Update left it, free ones too */
    [[nodiscard]] TArrayView<const FGroup> GetGroups() const { return Groups; }

    /** The groups that changed since FinishChanges, each once */
    [[nodiscard]] TArrayView<const int32> GetChangedGroups() const { return ChangedGroups; }

private: // Types
    /** What is known of a number */
    struct FRecord final
    {
        /** The member as it was last set */
        FMember Member;

        /** The group it is in, or IndexNone */
        int32 Group = IndexNone;

        /** True while it is set, once it changed its place, and while it waits for Update */
        bool bSet = false;
        bool bMoves = false;
        bool bChanged = false;
    };

    /** A part of the world: a leaf has a group, and a branch is cut in two across one axis */
    struct FNode final
    {
        /** The branch it is a half of, or IndexNone */
        int32 Parent = IndexNone;

        /** Its halves, or IndexNone for a leaf */
        int32 Low = IndexNone;
        int32 High = IndexNone;

        /** Its group, or IndexNone for a branch */
        int32 Group = IndexNone;

        /** Where it is cut: what lies below Cut on Axis is in Low */
        int32 Axis = 0;
        float Cut = 0.0f;

        [[nodiscard]] bool IsLeaf() const { return Low == IndexNone; }
    };

private: // Functions
    /** Lists Number for the next Update, once */
    void MarkMember(int32 Number);

    /** Lists the group Index among the changed ones, once */
    void MarkGroup(int32 Index);

    /** The tree that Record belongs in: things of like size share one, and what moves has its own */
    [[nodiscard]] static int32 GetTree(const FRecord& Record);

    /** The leaf of Tree where Place lies, or IndexNone in an empty tree */
    [[nodiscard]] int32 FindLeaf(int32 Tree, const FVector& Place) const;

    /** Puts the members Numbers[First] to Numbers[End - 1] into the part Node of the world */
    void Insert(int32 Node, TArray<int32>& Numbers, int32 First, int32 End);

    /** Makes Node, which has neither halves nor a group, hold the members Numbers[First] to Numbers[End - 1] */
    void Build(int32 Node, TArray<int32>& Numbers, int32 First, int32 End);

    /** The axis along which the centers of the members Numbers[First] to Numbers[End - 1] spread the most */
    [[nodiscard]] int32 FindLongestAxis(const TArray<int32>& Numbers, int32 First, int32 End) const;

    /** Adds the member Number to the group Group, which has room */
    void AddToGroup(int32 Group, int32 Number);

    /** Takes the member Number out of its group */
    void TakeFromGroup(int32 Number);

    /** Gives the members of the leaf Node to the other half of its parent, which takes the place of the parent */
    void Dissolve(int32 Node);

    /** Works out what the group Index says of its members */
    void MeasureGroup(int32 Index);

    /** A free node under Parent, or a new one */
    int32 TakeNode(int32 Parent);

    /** A free group for the leaf Node, or a new one */
    int32 TakeGroup(int32 Node);

    /** Frees the group Index, whose members are in none then */
    void FreeGroup(int32 Index);

private: // Variables
    /** How many members a new group gets, which leaves room for a few that come later */
    static constexpr int32 UsualMembers = 56;

    /** How many kinds of size there are, the radius of the largest of the first kind, and how many times larger each next one is */
    static constexpr int32 SizeCount = 8;
    static constexpr float SmallestSize = 50.0f;
    static constexpr float SizeStep = 4.0f;

    /** By number */
    TArray<FRecord> Records;

    /** The numbers that were set or removed since the last Update */
    TArray<int32> ChangedMembers;

    /** The parts of the world, and the free ones among them */
    TArray<FNode> Nodes;
    TArray<int32> FreeNodes;

    /** The whole world for still things of each size, then for those that move; IndexNone while it has none */
    int32 Roots[2 * SizeCount];

    /** By group: the GPU data, its leaf and a changed flag; and the free ones among them */
    TArray<FGroup> Groups;
    TArray<int32> GroupNodes;
    TArray<uint8> GroupMarks;
    TArray<int32> FreeGroups;

    /** The groups that changed since FinishChanges */
    TArray<int32> ChangedGroups;
};

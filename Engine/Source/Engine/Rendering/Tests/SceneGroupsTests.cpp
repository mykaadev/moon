#include "Rendering/Objects/MSceneGroups.h"

#include <doctest/doctest.h>

// Things strewn over a field, some small and some large, and what their groups must say of them
struct FStrewnThings final
{
    TArray<MSceneGroups::FMember> Members;
    TArray<uint8> Set;
    MSceneGroups Groups;

    /** Puts the thing Number somewhere that Seed decides */
    void Place(int32 Number, uint32 Seed)
    {
        const uint32 Hash = (Seed * 2654435761u) ^ (Seed >> 7);
        MSceneGroups::FMember Member;
        Member.Center = FVector(static_cast<float>(Hash % 40009), static_cast<float>((Hash >> 9) % 40009), static_cast<float>(Hash % 97));
        Member.Radius = Number % 50 == 0 ? 3000.0f : 80.0f;
        Member.Kinds = 1u << (Number % 5);
        if (Number >= Members.Num())
        {
            Members.SetNum(Number + 1);
            Set.SetNum(Number + 1, 0);
        }
        Members[Number] = Member;
        Set[Number] = 1;
        Groups.Set(Number, Member);
    }

    /** True when each thing that is set is in one group, and each group says what holds for all of its things */
    [[nodiscard]] bool AreKept() const
    {
        TArray<int32> Found;
        Found.SetNum(Members.Num(), 0);
        for (const MSceneGroups::FGroup& Group : Groups.GetGroups())
        {
            for (uint32 Place = 0; Place < Group.Count; ++Place)
            {
                const int32 Number = static_cast<int32>(Group.Members[Place]);
                const MSceneGroups::FMember& Member = Members[Number];
                ++Found[Number];
                if ((Member.Center - Group.Center).Length() + Member.Radius > Group.Radius || Member.Radius > Group.LargestRadius
                    || (Member.Kinds & ~Group.Kinds) != 0)
                {
                    return false;
                }
            }
        }
        for (int32 Number = 0; Number < Members.Num(); ++Number)
        {
            if (Found[Number] != Set[Number])
            {
                return false;
            }
        }
        return true;
    }

    /** How many groups have a thing */
    [[nodiscard]] int32 CountGroups() const
    {
        int32 Count = 0;
        for (const MSceneGroups::FGroup& Group : Groups.GetGroups())
        {
            Count += Group.Count > 0 ? 1 : 0;
        }
        return Count;
    }
};

TEST_CASE("Scene groups hold everything that is placed while it comes, moves and goes")
{
    FStrewnThings Things;
    for (int32 Number = 0; Number < 6000; ++Number)
    {
        Things.Place(Number, static_cast<uint32>(Number));
    }
    Things.Groups.Update();
    CHECK(Things.AreKept());
    CHECK(Things.CountGroups() < 6000 / 40);
    for (uint32 Round = 1; Round <= 6; ++Round)
    {
        for (int32 Number = static_cast<int32>(Round); Number < 6000; Number += 7)
        {
            Things.Place(Number, static_cast<uint32>(Number) + Round * 7919);
        }
        for (int32 Number = static_cast<int32>(Round) * 850; Number < static_cast<int32>(Round) * 850 + 700; ++Number)
        {
            Things.Groups.Remove(Number);
            Things.Set[Number] = 0;
        }
        Things.Groups.Update();
        CHECK(Things.AreKept());
    }
}

TEST_CASE("One thing that moves changes only the groups it leaves and joins")
{
    FStrewnThings Things;
    for (int32 Number = 0; Number < 6000; ++Number)
    {
        Things.Place(Number, static_cast<uint32>(Number));
    }
    Things.Groups.Update();
    Things.Groups.FinishChanges();
    for (uint32 Step = 1; Step <= 3; ++Step)
    {
        Things.Place(77, Step * 31337);
        Things.Groups.Update();
        CHECK(Things.AreKept());
        CHECK(Things.Groups.GetChangedGroups().Num() <= 2);
        Things.Groups.FinishChanges();
    }
}

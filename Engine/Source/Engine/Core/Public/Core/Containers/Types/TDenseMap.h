#pragma once

#include "Core/Containers/Types/TArray.h"
#include "Core/Misc/Libraries/LCheckLibrary.h"
#include "Core/Templates/Types/TypeHash.h"
#include "Core/Templates/Types/Utility.h"
#include "Core/Types/CoreTypes.h"

// A map for what is looked up all the time: its pairs lie side by side, so it finds and walks them several times faster than a
// TMap. In exchange, adding or removing a pair can move the others, so keep no pointer to a value longer than that
template <typename KeyType, typename ValueType>
class TDenseMap final
{
public: // Types
    /** A key and its value */
    struct FPair final
    {
        /** The key, which stays as it is while the pair is in the map */
        KeyType Key;

        /** Its value */
        ValueType Value;
    };

public: // Functions
    /** Constructor */
    TDenseMap() = default;

    /** Number of pairs */
    [[nodiscard]] int32 Num() const { return Pairs.Num(); }

    /** True when the map has no pairs */
    [[nodiscard]] bool IsEmpty() const { return Pairs.IsEmpty(); }

    /** Removes every pair and keeps the memory */
    void Clear()
    {
        Pairs.Clear();
        for (FSpot& Spot : Spots)
        {
            Spot.Pair = IndexNone;
        }
    }

    /** Makes room for Count pairs */
    void Reserve(int32 Count)
    {
        Pairs.Reserve(Count);
        MakeSpots(Count);
    }

    /** Sets the value for Key and replaces any existing one. Returns the stored value */
    ValueType& Add(const KeyType& Key, ValueType Value)
    {
        ValueType& Stored = FindOrAdd(Key);
        Stored = MoveTemp(Value);
        return Stored;
    }

    /** The value for Key. Adds a default-constructed value when Key is missing */
    ValueType& FindOrAdd(const KeyType& Key)
    {
        const uint32 Hash = GetHash(Key);
        if (const int32 Spot = FindSpot(Key, Hash); Spot != IndexNone)
        {
            return Pairs[Spots[Spot].Pair].Value;
        }
        MakeSpots(Pairs.Num() + 1);
        PutInSpot(Hash, Pairs.Num());
        FPair& Pair = Pairs.Emplace();
        Pair.Key = Key;
        return Pair.Value;
    }

    /** The value for Key, or null when Key is missing */
    [[nodiscard]] ValueType* Find(const KeyType& Key)
    {
        const int32 Spot = FindSpot(Key, GetHash(Key));
        return Spot != IndexNone ? &Pairs[Spots[Spot].Pair].Value : nullptr;
    }

    /** The value for Key, or null when Key is missing */
    [[nodiscard]] const ValueType* Find(const KeyType& Key) const
    {
        const int32 Spot = FindSpot(Key, GetHash(Key));
        return Spot != IndexNone ? &Pairs[Spots[Spot].Pair].Value : nullptr;
    }

    /** The value for Key. Checks that Key exists */
    [[nodiscard]] const ValueType& FindChecked(const KeyType& Key) const
    {
        const ValueType* const Value = Find(Key);
        ENGINE_CHECKF(Value != nullptr, "TDenseMap::FindChecked was called with a key that is not in the map.");
        return *Value;
    }

    /** True when Key is in the map */
    [[nodiscard]] bool Contains(const KeyType& Key) const { return Find(Key) != nullptr; }

    /** Removes Key and its value; the last pair takes its place. Returns false when Key was not in the map */
    bool Remove(const KeyType& Key)
    {
        const int32 Spot = FindSpot(Key, GetHash(Key));
        if (Spot == IndexNone)
        {
            return false;
        }
        const int32 Pair = Spots[Spot].Pair;
        LeaveSpot(Spot);
        const int32 Last = Pairs.Num() - 1;
        if (Pair != Last)
        {
            const uint32 Hash = GetHash(Pairs[Last].Key);
            Spots[FindSpot(Pairs[Last].Key, Hash)].Pair = Pair;
            Pairs[Pair] = MoveTemp(Pairs[Last]);
        }
        Pairs.SetNum(Last);
        return true;
    }

    /** The first pair, for range-based for loops: `for (const auto& [Key, Value] : Map)` */
    [[nodiscard]] const FPair* begin() const { return Pairs.GetData(); }

    /** One past the last pair, for range-based for loops */
    [[nodiscard]] const FPair* end() const { return Pairs.GetData() + Pairs.Num(); }

private: // Types
    /** Where the pair of a hash is */
    struct FSpot final
    {
        /** The place of the pair, or IndexNone for a free spot */
        int32 Pair = IndexNone;

        /** The hash of its key, so most other keys are told apart without a look at the pair */
        uint32 Hash = 0;
    };

private: // Functions
    /** The hash of Key, with its bits mixed so that keys in steps of any size spread out */
    [[nodiscard]] static uint32 GetHash(const KeyType& Key)
    {
        return static_cast<uint32>((static_cast<uint64>(FTypeHasher()(Key)) * 0x9e3779b97f4a7c15ull) >> 32);
    }

    /** The spot after Spot, the first one again after the last */
    [[nodiscard]] int32 GetNext(int32 Spot) const { return (Spot + 1) & (Spots.Num() - 1); }

    /** The spot where the look for Hash starts */
    [[nodiscard]] int32 GetHome(uint32 Hash) const { return static_cast<int32>(Hash & static_cast<uint32>(Spots.Num() - 1)); }

    /** The spot of Key, or IndexNone */
    [[nodiscard]] int32 FindSpot(const KeyType& Key, uint32 Hash) const
    {
        if (Pairs.IsEmpty())
        {
            return IndexNone;
        }

        // At most half of the spots are taken, so a free one always ends the walk
        for (int32 Spot = GetHome(Hash); Spots[Spot].Pair != IndexNone; Spot = GetNext(Spot))
        {
            if (Spots[Spot].Hash == Hash && Pairs[Spots[Spot].Pair].Key == Key)
            {
                return Spot;
            }
        }
        return IndexNone;
    }

    /** Notes that the pair at Pair has a key of Hash */
    void PutInSpot(uint32 Hash, int32 Pair)
    {
        int32 Spot = GetHome(Hash);
        while (Spots[Spot].Pair != IndexNone)
        {
            Spot = GetNext(Spot);
        }
        Spots[Spot].Pair = Pair;
        Spots[Spot].Hash = Hash;
    }

    /** Frees Spot, and moves back what comes after it so that no walk ends too early */
    void LeaveSpot(int32 Spot)
    {
        const int32 Mask = Spots.Num() - 1;
        for (int32 Next = GetNext(Spot); Spots[Next].Pair != IndexNone; Next = GetNext(Next))
        {
            // One stays where it is when its walk starts after the free spot
            if (((Next - GetHome(Spots[Next].Hash)) & Mask) >= ((Next - Spot) & Mask))
            {
                Spots[Spot] = Spots[Next];
                Spot = Next;
            }
        }
        Spots[Spot].Pair = IndexNone;
    }

    /** Makes enough spots for Count pairs, twice as many or more, always a power of two */
    void MakeSpots(int32 Count)
    {
        static constexpr int32 FewestSpots = 16;
        int32 Wanted = Spots.IsEmpty() ? FewestSpots : Spots.Num();
        while (Wanted < Count * 2)
        {
            Wanted *= 2;
        }
        if (Wanted == Spots.Num())
        {
            return;
        }
        Spots.Clear();
        Spots.SetNum(Wanted);
        for (int32 Pair = 0; Pair < Pairs.Num(); ++Pair)
        {
            PutInSpot(GetHash(Pairs[Pair].Key), Pair);
        }
    }

private: // Variables
    /** The pairs, side by side */
    TArray<FPair> Pairs;

    /** By hash: which pair it is */
    TArray<FSpot> Spots;
};

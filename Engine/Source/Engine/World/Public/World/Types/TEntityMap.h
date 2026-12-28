#pragma once

#include "Core/CoreMinimal.h"

// What a system keeps for each entity, by the entity's number. It goes straight to the place of a number, without a search, so it
// is the fastest map there is for entities. In exchange it needs four bytes for each entity of the world, and adding or removing a
// pair can move the others, so keep no pointer to a value longer than that
template <typename ValueType>
class TEntityMap final
{
public: // Types
    /** The number of an entity and its value */
    struct FPair final
    {
        /** The number, which stays as it is while the pair is in the map */
        uint32 Key = 0;

        /** Another pair in the same place, or IndexNone: an entity that is gone and a new one can share theirs for a while */
        int32 Next = IndexNone;

        /** Its value */
        ValueType Value = ValueType();
    };

    /** The bits of a number that tell the place of its entity; the others count how often the place was used again */
    static constexpr uint32 PlaceBits = 0xFFFFF;

public: // Functions
    /** Constructor */
    TEntityMap() = default;

    /** Number of pairs */
    [[nodiscard]] int32 Num() const { return Pairs.Num(); }

    /** True when the map has no pairs */
    [[nodiscard]] bool IsEmpty() const { return Pairs.IsEmpty(); }

    /** Removes every pair */
    void Clear()
    {
        Pairs.Clear();
        Places.Clear();
    }

    /** Sets the value for Number and replaces any existing one. Returns the stored value */
    ValueType& Add(uint32 Number, ValueType Value)
    {
        ValueType& Stored = FindOrAdd(Number);
        Stored = MoveTemp(Value);
        return Stored;
    }

    /** The value for Number. Adds a default-constructed value when Number is missing */
    ValueType& FindOrAdd(uint32 Number)
    {
        if (ValueType* const Found = Find(Number))
        {
            return *Found;
        }
        const int32 Place = GetPlace(Number);
        if (Place >= Places.Num())
        {
            Places.SetNum(LMathLibrary::Max(Place + 1, Places.Num() * 2), IndexNone);
        }
        FPair& Pair = Pairs.Emplace();
        Pair.Key = Number;
        Pair.Next = Places[Place];
        Places[Place] = Pairs.Num() - 1;
        return Pair.Value;
    }

    /** The value for Number, or null when Number is missing */
    [[nodiscard]] const ValueType* Find(uint32 Number) const
    {
        const int32 Place = GetPlace(Number);
        for (int32 Pair = Place < Places.Num() ? Places[Place] : IndexNone; Pair != IndexNone; Pair = Pairs[Pair].Next)
        {
            if (Pairs[Pair].Key == Number)
            {
                return &Pairs[Pair].Value;
            }
        }
        return nullptr;
    }

    /** The value for Number, or null when Number is missing */
    [[nodiscard]] ValueType* Find(uint32 Number)
    {
        return const_cast<ValueType*>(static_cast<const TEntityMap*>(this)->Find(Number));
    }

    /** True when Number is in the map */
    [[nodiscard]] bool Contains(uint32 Number) const { return Find(Number) != nullptr; }

    /** Removes Number and its value; the last pair takes its place. Returns false when Number was not in the map */
    bool Remove(uint32 Number)
    {
        if (!Contains(Number))
        {
            return false;
        }
        int32& Link = FindLink(Number);
        const int32 Pair = Link;
        Link = Pairs[Pair].Next;
        const int32 Last = Pairs.Num() - 1;
        if (Pair != Last)
        {
            FindLink(Pairs[Last].Key) = Pair;
            Pairs[Pair] = MoveTemp(Pairs[Last]);
        }
        Pairs.SetNum(Last);
        return true;
    }

    /** The first pair, for range-based for loops: `for (const auto& [Number, Next, Value] : Map)` */
    [[nodiscard]] const FPair* begin() const { return Pairs.GetData(); }

    /** One past the last pair, for range-based for loops */
    [[nodiscard]] const FPair* end() const { return Pairs.GetData() + Pairs.Num(); }

private: // Functions
    /** The place of Number */
    [[nodiscard]] static int32 GetPlace(uint32 Number) { return static_cast<int32>(Number & PlaceBits); }

    /** What tells where the pair of Number is, which is in the map: its place, or the pair before it there */
    [[nodiscard]] int32& FindLink(uint32 Number)
    {
        int32* Link = &Places[GetPlace(Number)];
        while (Pairs[*Link].Key != Number)
        {
            Link = &Pairs[*Link].Next;
        }
        return *Link;
    }

private: // Variables
    /** The pairs, side by side */
    TArray<FPair> Pairs;

    /** By place: its newest pair, or IndexNone */
    TArray<int32> Places;
};

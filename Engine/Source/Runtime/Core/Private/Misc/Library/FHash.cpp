#include "Misc/Library/FHash.h"

#include "Templates/TypeHash.h"

#include <bit>
#include <cstring>

uint64 FHash::Floats(uint64 Seed, TArrayView<const float> Values)
{
    for (const float Value : Values)
    {
        Seed = HashCombine(Seed, std::bit_cast<uint32>(Value));
    }
    return Seed;
}

uint64 FHash::Bytes(uint64 Seed, TArrayView<const uint8> Bytes)
{
    // Eight bytes at a time, then the rest one by one
    const int32 Words = Bytes.Num() / 8;
    for (int32 Word = 0; Word < Words; ++Word)
    {
        uint64 Value = 0;
        std::memcpy(&Value, Bytes.GetData() + Word * 8, sizeof(Value));
        Seed = HashCombine(Seed, Value);
    }
    for (int32 Index = Words * 8; Index < Bytes.Num(); ++Index)
    {
        Seed = HashCombine(Seed, Bytes[Index]);
    }
    return HashCombine(Seed, static_cast<uint64>(Bytes.Num()));
}

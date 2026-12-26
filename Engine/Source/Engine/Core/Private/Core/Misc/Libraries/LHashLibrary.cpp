#include "Core/Misc/Libraries/LHashLibrary.h"

#include "Core/Math/Libraries/LMathLibrary.h"
#include "Core/Misc/Libraries/LMemoryLibrary.h"
#include "Core/Templates/Types/TypeHash.h"

// The five odd 64-bit primes the byte hash mixes with
static constexpr uint64 HashPrime1 = 0x9E3779B185EBCA87ull;
static constexpr uint64 HashPrime2 = 0xC2B2AE3D27D4EB4Full;
static constexpr uint64 HashPrime3 = 0x165667B19E3779F9ull;
static constexpr uint64 HashPrime4 = 0x85EBCA77C2B2AE63ull;
static constexpr uint64 HashPrime5 = 0x27D4EB2F165667C5ull;

uint64 LHashLibrary::Floats(uint64 Seed, TArrayView<const float> Values)
{
    for (const float Value : Values)
    {
        Seed = HashCombine(Seed, LMathLibrary::BitCast<uint32>(Value));
    }
    return Seed;
}

uint64 LHashLibrary::Bytes(uint64 Seed, TArrayView<const uint8> Bytes)
{
    const uint8* Data = Bytes.GetData();
    const uint8* const End = Data + Bytes.Num();

    // Four lanes take 32 bytes a step, so the processor works on them side by side
    uint64 Hash = 0;
    if (Bytes.Num() >= 32)
    {
        uint64 Lanes[4] = {Seed + HashPrime1 + HashPrime2, Seed + HashPrime2, Seed, Seed - HashPrime1};
        for (; Data + 32 <= End; Data += 32)
        {
            for (int32 Lane = 0; Lane < 4; ++Lane)
            {
                Lanes[Lane] = Round(Lanes[Lane], Read64(Data + Lane * 8));
            }
        }
        Hash = LMathLibrary::RotateLeft(Lanes[0], 1) + LMathLibrary::RotateLeft(Lanes[1], 7) + LMathLibrary::RotateLeft(Lanes[2], 12) + LMathLibrary::RotateLeft(Lanes[3], 18);
        for (const uint64 Lane : Lanes)
        {
            Hash = Merge(Hash, Lane);
        }
    }
    else
    {
        Hash = Seed + HashPrime5;
    }
    Hash += static_cast<uint64>(Bytes.Num());

    // The last bytes, 8, 4, then 1 at a time
    for (; Data + 8 <= End; Data += 8)
    {
        Hash = LMathLibrary::RotateLeft(Hash ^ Round(0, Read64(Data)), 27) * HashPrime1 + HashPrime4;
    }
    if (Data + 4 <= End)
    {
        Hash = LMathLibrary::RotateLeft(Hash ^ (Read32(Data) * HashPrime1), 23) * HashPrime2 + HashPrime3;
        Data += 4;
    }
    for (; Data < End; ++Data)
    {
        Hash = LMathLibrary::RotateLeft(Hash ^ (*Data * HashPrime5), 11) * HashPrime1;
    }

    // Spreads every input bit over every output bit
    Hash ^= Hash >> 33;
    Hash *= HashPrime2;
    Hash ^= Hash >> 29;
    Hash *= HashPrime3;
    Hash ^= Hash >> 32;
    return Hash;
}

uint64 LHashLibrary::Read64(const uint8* At)
{
    uint64 Value = 0;
    LMemoryLibrary::Copy(&Value, At, sizeof(Value));
    return Value;
}

uint64 LHashLibrary::Read32(const uint8* At)
{
    uint32 Value = 0;
    LMemoryLibrary::Copy(&Value, At, sizeof(Value));
    return Value;
}

uint64 LHashLibrary::Round(uint64 Lane, uint64 Input)
{
    return LMathLibrary::RotateLeft(Lane + Input * HashPrime2, 31) * HashPrime1;
}

uint64 LHashLibrary::Merge(uint64 Hash, uint64 Lane)
{
    return (Hash ^ Round(0, Lane)) * HashPrime1 + HashPrime4;
}

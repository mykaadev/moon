#include "Core/Misc/Types/FGuid.h"

#include "Core/Strings/Libraries/LCharLibrary.h"

#include <random>

FGuid FGuid::NewGuid()
{
    thread_local std::mt19937_64 Generator(std::random_device{}());

    const uint64 High = Generator();
    const uint64 Low = Generator();

    FGuid Guid;
    Guid.A = static_cast<uint32>(High >> 32);
    Guid.B = static_cast<uint32>(High);
    Guid.C = static_cast<uint32>(Low >> 32);
    Guid.D = static_cast<uint32>(Low);

    // Mark the value as a random (version 4, variant 1) UUID
    Guid.B = (Guid.B & 0xFFFF0FFFu) | 0x00004000u;
    Guid.C = (Guid.C & 0x3FFFFFFFu) | 0x80000000u;
    return Guid;
}

FGuid FGuid::FromHash(uint64 Hash)
{
    // A second hash fills the low half; its last bit is set so the identifier is never all zeros
    const uint64 Second = HashCombine(Hash, 0x7E44A1);
    FGuid Guid;
    Guid.A = static_cast<uint32>(Hash >> 32);
    Guid.B = static_cast<uint32>(Hash);
    Guid.C = static_cast<uint32>(Second >> 32);
    Guid.D = static_cast<uint32>(Second) | 1;
    return Guid;
}

TOptional<FGuid> FGuid::Parse(FStringView Text)
{
    // 8-4-4-4-12 hex digits, separated by dashes
    if (Text.Len() != 36 || Text[8] != '-' || Text[13] != '-' || Text[18] != '-' || Text[23] != '-')
    {
        return {};
    }

    uint32 Words[4] = {};
    int32 DigitCount = 0;
    for (int32 Index = 0; Index < Text.Len(); ++Index)
    {
        // The dashes sit only where the check above found them; anywhere else, one is not a digit
        if (Index == 8 || Index == 13 || Index == 18 || Index == 23)
        {
            continue;
        }
        const int32 Digit = LCharLibrary::GetHexValue(Text[Index]);
        if (Digit < 0)
        {
            return {};
        }

        uint32& Word = Words[DigitCount / 8];
        Word = (Word << 4) | static_cast<uint32>(Digit);
        ++DigitCount;
    }

    return FGuid(Words[0], Words[1], Words[2], Words[3]);
}

FString FGuid::ToString() const
{
    return FString::Format("{:08x}-{:04x}-{:04x}-{:04x}-{:04x}{:08x}",
        A, B >> 16, B & 0xFFFFu, C >> 16, C & 0xFFFFu, D);
}

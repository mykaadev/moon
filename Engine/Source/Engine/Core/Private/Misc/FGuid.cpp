#include "Misc/FGuid.h"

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
        const char Character = Text[Index];

        uint32 Digit = 0;
        if (Character >= '0' && Character <= '9')
        {
            Digit = static_cast<uint32>(Character - '0');
        }
        else if (Character >= 'a' && Character <= 'f')
        {
            Digit = static_cast<uint32>(Character - 'a' + 10);
        }
        else if (Character >= 'A' && Character <= 'F')
        {
            Digit = static_cast<uint32>(Character - 'A' + 10);
        }
        else
        {
            return {};
        }

        uint32& Word = Words[DigitCount / 8];
        Word = (Word << 4) | Digit;
        ++DigitCount;
    }

    return FGuid{Words[0], Words[1], Words[2], Words[3]};
}

FString FGuid::ToString() const
{
    return FString::Format("{:08x}-{:04x}-{:04x}-{:04x}-{:04x}{:08x}",
        A, B >> 16, B & 0xFFFFu, C >> 16, C & 0xFFFFu, D);
}

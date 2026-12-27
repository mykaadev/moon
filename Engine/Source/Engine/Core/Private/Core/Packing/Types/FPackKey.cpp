#include "Core/Packing/Types/FPackKey.h"

#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Core/Packing/Libraries/LRandomBytesLibrary.h"

TResult<FPackKey> FPackKey::MakeNew()
{
    FPackKey Key;
    if (!LRandomBytesLibrary::Fill(TArrayView<uint8>(&Key.Bytes[0], ByteCount)))
    {
        return MakeError("This computer gives no secret numbers for a key.");
    }
    return Key;
}

TOptional<FPackKey> FPackKey::FromText(FStringView Text)
{
    const FStringView Trimmed = Text.TrimStartAndEnd();
    if (Trimmed.Len() != ByteCount * 2)
    {
        return {};
    }
    const auto ToNumber = [](char Letter)
    {
        return Letter >= '0' && Letter <= '9' ? Letter - '0' : Letter >= 'a' && Letter <= 'f' ? Letter - 'a' + 10 : Letter >= 'A' && Letter <= 'F' ? Letter - 'A' + 10 : -1;
    };
    FPackKey Key;
    for (int32 Index = 0; Index < ByteCount; ++Index)
    {
        const int32 High = ToNumber(Trimmed[Index * 2]);
        const int32 Low = ToNumber(Trimmed[Index * 2 + 1]);
        if (High < 0 || Low < 0)
        {
            return {};
        }
        Key.Bytes[Index] = static_cast<uint8>(High * 16 + Low);
    }
    return Key;
}

FString FPackKey::ToText() const
{
    FString Text;
    for (int32 Index = 0; Index < ByteCount; ++Index)
    {
        Text += FString::Format("{:02x}", Bytes[Index]);
    }
    return Text;
}

uint64 FPackKey::GetId() const
{
    static constexpr uint64 Seed = 0x6D6F6F6E;
    return LHashLibrary::Bytes(Seed, TArrayView<const uint8>(&Bytes[0], ByteCount));
}

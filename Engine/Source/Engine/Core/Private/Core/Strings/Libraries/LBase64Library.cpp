#include "Core/Strings/Libraries/LBase64Library.h"

FString LBase64Library::Encode(TArrayView<const uint8> Bytes)
{
    static constexpr char Letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    TArray<char> Text;
    Text.Reserve((Bytes.Num() + 2) / 3 * 4);

    // Three bytes are four letters of six bits each
    for (int32 Index = 0; Index < Bytes.Num(); Index += 3)
    {
        const int32 Left = Bytes.Num() - Index;
        const uint32 Bits = static_cast<uint32>(Bytes[Index]) << 16 | (Left > 1 ? static_cast<uint32>(Bytes[Index + 1]) << 8 : 0)
            | (Left > 2 ? static_cast<uint32>(Bytes[Index + 2]) : 0);
        Text.Add(Letters[Bits >> 18]);
        Text.Add(Letters[Bits >> 12 & 63]);
        Text.Add(Left > 1 ? Letters[Bits >> 6 & 63] : '=');
        Text.Add(Left > 2 ? Letters[Bits & 63] : '=');
    }
    return FString(FStringView(Text.GetData(), Text.Num()));
}

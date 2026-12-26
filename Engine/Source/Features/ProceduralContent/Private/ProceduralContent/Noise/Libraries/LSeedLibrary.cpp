#include "ProceduralContent/Noise/Libraries/LSeedLibrary.h"

uint64 LSeedLibrary::Combine(uint64 Seed, FStringView Name)
{
    // FNV-1a over the bytes of the name, so the same name gives the same seed on every computer
    uint64 Hash = 0xCBF29CE484222325ull;
    for (const char Character : Name)
    {
        Hash = (Hash ^ static_cast<uint8>(Character)) * 0x100000001B3ull;
    }
    return Combine(Seed, Hash);
}

int32 LSeedLibrary::PickWeighted(uint64 Hash, TArrayView<const float> Weights)
{
    float Total = 0.0f;
    for (const float Weight : Weights)
    {
        Total += LMathLibrary::Max(Weight, 0.0f);
    }
    if (Total <= 0.0f)
    {
        return IndexNone;
    }
    float Left = ToFraction(Hash) * Total;
    int32 Last = IndexNone;
    for (int32 Index = 0; Index < Weights.Num(); ++Index)
    {
        if (Weights[Index] <= 0.0f)
        {
            continue;
        }
        Last = Index;
        Left -= Weights[Index];
        if (Left < 0.0f)
        {
            return Index;
        }
    }
    return Last;
}

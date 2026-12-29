#include "World/Objects/MTouchingPairs.h"

void MTouchingPairs::StartStep()
{
    Ended.Clear();
    bForgot = !Forgotten.IsEmpty() || !Lost.IsEmpty();
    if (!bForgot)
    {
        return;
    }
    for (const FPair& Pair : Lost)
    {
        if (const int32* const Place = Places.Find(GetKey(Pair.A, Pair.B)))
        {
            Pairs[*Place].ShapePairs -= Pair.ShapePairs;
        }
    }
    Lost.Clear();
    for (FPair& Pair : Pairs)
    {
        if (Forgotten.Contains(Pair.A) || Forgotten.Contains(Pair.B))
        {
            Pair.ShapePairs = 0;
        }
    }
    Forgotten.Clear();
}

void MTouchingPairs::Lose(FEntity A, FEntity B)
{
    if (A.IsValid() && B.IsValid())
    {
        FPair& Pair = Lost.Emplace();
        Pair.A = A;
        Pair.B = B;
        Pair.ShapePairs = 1;
    }
}

bool MTouchingPairs::SetTouching(FEntity A, FEntity B, bool bTouching)
{
    if (!A.IsValid() || !B.IsValid())
    {
        return false;
    }
    const uint64 Key = GetKey(A, B);
    if (const int32* const Place = Places.Find(Key))
    {
        FPair& Pair = Pairs[*Place];
        Pair.ShapePairs += bTouching ? 1 : -1;
        if (Pair.ShapePairs > 0)
        {
            return false;
        }
        End(*Place);
        return true;
    }
    if (!bTouching)
    {
        return false;
    }
    Places.Add(Key, Pairs.Num());
    FPair& Began = Pairs.Emplace();
    Began.A = A;
    Began.B = B;
    Began.ShapePairs = 1;
    return true;
}

void MTouchingPairs::FinishStep()
{
    for (int32 Place = bForgot ? Pairs.Num() - 1 : IndexNone; Place >= 0; --Place)
    {
        if (Pairs[Place].ShapePairs <= 0)
        {
            End(Place);
        }
    }
    bForgot = false;
}

TArray<FEntity> MTouchingPairs::GetTouching(FEntity Entity) const
{
    TArray<FEntity> Found;
    for (const FPair& Pair : Pairs)
    {
        if (Pair.A == Entity)
        {
            Found.Add(Pair.B);
        }
        else if (Pair.B == Entity)
        {
            Found.Add(Pair.A);
        }
    }
    return Found;
}

uint64 MTouchingPairs::GetKey(FEntity A, FEntity B)
{
    const uint32 Low = LMathLibrary::Min(A.GetNumber(), B.GetNumber());
    const uint32 High = LMathLibrary::Max(A.GetNumber(), B.GetNumber());
    return static_cast<uint64>(High) << 32 | Low;
}

void MTouchingPairs::End(int32 Place)
{
    Ended.Add(Pairs[Place]);
    Places.Remove(GetKey(Pairs[Place].A, Pairs[Place].B));
    const FPair Last = Pairs.Pop();
    if (Place < Pairs.Num())
    {
        Pairs[Place] = Last;
        Places.Add(GetKey(Last.A, Last.B), Place);
    }
}

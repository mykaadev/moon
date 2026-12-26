#include "Rendering/Libraries/LClusterRoomLibrary.h"

TArray<uint64> LClusterRoomLibrary::Share(TArrayView<const uint64> Asked, TArrayView<const uint64> Used, uint64 Most)
{
    TArray<uint64> Out;
    Out.SetNum(Asked.Num());
    if (Used.Num() == Asked.Num())
    {
        // Half as much again, for what a turn of the camera brings into view before the next answer
        TArray<uint64> Likely;
        for (int32 Index = 0; Index < Asked.Num(); ++Index)
        {
            Likely.Add(LMathLibrary::Min(Asked[Index], Used[Index] + Used[Index] / 2));
        }
        Divide(Likely, Most, Out);
    }
    TArray<uint64> Left;
    uint64 Room = Most;
    for (int32 Index = 0; Index < Asked.Num(); ++Index)
    {
        Left.Add(Asked[Index] - Out[Index]);
        Room -= Out[Index];
    }
    Divide(Left, Room, Out);
    return Out;
}

void LClusterRoomLibrary::Divide(TArrayView<const uint64> Wanted, uint64 Room, TArray<uint64>& Out)
{
    uint64 All = 0;
    for (const uint64 Want : Wanted)
    {
        All += Want;
    }
    for (int32 Index = 0; Index < Wanted.Num(); ++Index)
    {
        Out[Index] += All <= Room ? Wanted[Index] : Wanted[Index] * Room / All;
    }
}

#include "ProceduralContent/Assembly/Types/FPieceSet.h"

int32 FPieceSet::FindPool(FStringView Name) const
{
    for (int32 Index = 0; Index < Pools.Num(); ++Index)
    {
        if (Pools[Index].Name == Name)
        {
            return Index;
        }
    }
    return IndexNone;
}

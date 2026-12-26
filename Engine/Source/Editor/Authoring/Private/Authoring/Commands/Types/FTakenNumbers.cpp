#include "Authoring/Commands/Types/FTakenNumbers.h"

int32 FTakenNumbers::Take(int32 From, const TFunction<bool(int32)>& IsTaken)
{
    int32 Number = From - 1;
    do
    {
        ++Number;
        if (Number >= First && Number <= Last)
        {
            Number = Last + 1;
        }
    } while (IsTaken(Number));

    // All from From on are taken now, and those known before when they touch
    if (From <= First || From > Last + 1)
    {
        First = From;
    }
    Last = Number;
    return Number;
}

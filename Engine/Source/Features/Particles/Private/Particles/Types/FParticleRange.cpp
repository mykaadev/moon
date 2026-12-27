#include "Particles/Types/FParticleRange.h"

FParticleEvent FParticleRange::MakeEvent(int32 Index, EParticleEvent What) const
{
    FParticleEvent Event;
    Event.What = What;
    Event.Place = FVector(X[Index], Y[Index], Z[Index]);
    Event.Speed = FVector(SpeedX[Index], SpeedY[Index], SpeedZ[Index]);
    Event.Up = Up[Index];
    Event.Color = StartColor[Index];
    Event.Id = Id[Index];
    Event.Seconds = Age[Index] * Life[Index];
    Event.Random = Random[Index];
    return Event;
}

#include "Audio/Library/FAudioSpace.h"


#include <cmath>

float FAudioSpace::GetAttenuation(FVector2 Listener, FVector2 Position, const FAudioHearing& Hearing)
{
    const float Distance = (Position - Listener).Length();
    const float Span = FMath::Max(Hearing.Far - Hearing.Near, 1.0f);
    const float Fade = FMath::Clamp((Distance - Hearing.Near) / Span, 0.0f, 1.0f);
    return (1.0f - Fade) * (1.0f - Fade);
}

float FAudioSpace::GetPan(FVector2 Listener, FVector2 Position, const FAudioHearing& Hearing)
{
    // On the top-down plane, the screen's right is the plane's X
    return FMath::Clamp((Position.X - Listener.X) / FMath::Max(Hearing.PanWidth, 1.0f), -1.0f, 1.0f);
}

void FAudioSpace::GetSpeakerGains(float Pan, float& OutLeft, float& OutRight)
{
    // Equal power: the two gains' squares add up to 1
    const float Angle = (FMath::Clamp(Pan, -1.0f, 1.0f) + 1.0f) * FMath::Pi * 0.25f;
    OutLeft = std::cos(Angle);
    OutRight = std::sin(Angle);
}

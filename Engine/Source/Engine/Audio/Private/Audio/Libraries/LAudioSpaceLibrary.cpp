#include "Audio/Libraries/LAudioSpaceLibrary.h"

float LAudioSpaceLibrary::GetAttenuation(FVector2 Listener, FVector2 Position, const FAudioHearing& Hearing)
{
    const float Distance = (Position - Listener).Length();
    const float Span = LMathLibrary::Max(Hearing.Far - Hearing.Near, 1.0f);
    const float Fade = LMathLibrary::Clamp((Distance - Hearing.Near) / Span, 0.0f, 1.0f);
    return (1.0f - Fade) * (1.0f - Fade);
}

float LAudioSpaceLibrary::GetPan(FVector2 Listener, FVector2 Position, const FAudioHearing& Hearing)
{
    // On the top-down plane, the screen's right is the plane's X
    return LMathLibrary::Clamp((Position.X - Listener.X) / LMathLibrary::Max(Hearing.PanWidth, 1.0f), -1.0f, 1.0f);
}

void LAudioSpaceLibrary::GetSpeakerGains(float Pan, float& OutLeft, float& OutRight)
{
    // Equal power: the two gains' squares add up to 1
    const float Angle = (LMathLibrary::Clamp(Pan, -1.0f, 1.0f) + 1.0f) * LMathLibrary::Pi * 0.25f;
    OutLeft = LMathLibrary::Cos(Angle);
    OutRight = LMathLibrary::Sin(Angle);
}

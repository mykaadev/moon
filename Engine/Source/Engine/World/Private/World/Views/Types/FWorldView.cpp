#include "World/Views/Types/FWorldView.h"

// A picture is taken to be at most this many times as wide as it is high
static constexpr float Widest = 2.6f;

bool FWorldView::MaySee(const FVector& Middle, float Radius) const
{
    const FVector Away = Middle - Eye;
    const float Along = FVector::DotProduct(Away, Forward);
    const bool bPerspective = HalfHeightAway > 0.0f;
    if (bPerspective && Along < -Radius)
    {
        return false;
    }
    const float Aside = LMathLibrary::Sqrt(LMathLibrary::Max(FVector::DotProduct(Away, Away) - Along * Along, 0.0f));
    const float Slope = HalfHeightAway * Widest;
    return Aside <= HalfHeight * Widest + LMathLibrary::Max(Along, 0.0f) * Slope + Radius * LMathLibrary::Sqrt(1.0f + Slope * Slope);
}

float FWorldView::GetDistance(const FVector& Location) const
{
    const FVector Away = Location - Eye;
    return HalfHeightAway > 0.0f ? Away.Length() : (Away - Forward * FVector::DotProduct(Away, Forward)).Length();
}

float FWorldView::GetShare(const FVector& Middle, float Size) const
{
    // From the closest that a part of it can be
    const float Distance = LMathLibrary::Max((Middle - Eye).Length() - Size, 1.0f);
    return Size * 0.5f / LMathLibrary::Max(HalfHeight + HalfHeightAway * Distance, 1.0e-3f);
}

FDetailView FWorldView::GetDetailView(float Pixels, float Lines) const
{
    return HalfHeightAway > 0.0f ? FDetailView::Perspective(Eye, 2.0f * HalfHeightAway / Lines, Pixels)
                                 : FDetailView::Orthographic(2.0f * HalfHeight / Lines, Pixels);
}

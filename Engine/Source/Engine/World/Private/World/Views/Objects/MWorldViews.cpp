#include "World/Views/Objects/MWorldViews.h"

void MWorldViews::Add(const FWorldView& View)
{
    if (bEnded)
    {
        Views.Clear();
        bEnded = false;
    }

    // A world that holds is drawn again and again in one frame of its own
    if (!Views.Contains(View))
    {
        static constexpr int32 Most = 16;
        if (Views.Num() == Most)
        {
            Views.RemoveAt(0);
        }
        Views.Add(View);
    }
}

void MWorldViews::Shift(const FVector& Offset)
{
    for (FWorldView& View : Views)
    {
        View.Eye -= Offset;
    }
}

bool MWorldViews::MaySee(const FVector& Middle, float Radius) const
{
    return Views.IsEmpty() || Views.ContainsByPredicate([&Middle, Radius](const FWorldView& View) { return View.MaySee(Middle, Radius); });
}

float MWorldViews::GetDistance(const FVector& Location) const
{
    float Closest = Views.IsEmpty() ? 0.0f : Views[0].GetDistance(Location);
    for (const FWorldView& View : Views)
    {
        Closest = LMathLibrary::Min(Closest, View.GetDistance(Location));
    }
    return Closest;
}

float MWorldViews::GetPixels(const FVector& Middle, float Size) const
{
    float Largest = Views.IsEmpty() ? 1.0f : 0.0f;
    for (const FWorldView& View : Views)
    {
        Largest = LMathLibrary::Max(Largest, View.GetShare(Middle, Size));
    }
    return Largest * Lines;
}

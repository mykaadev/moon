#include "AnimationGraphs/Data/FPoseShare.h"

#include "AnimationGraphs/MAnimationRun.h"

float FPoseShare::Step(MAnimationRun& Run) const
{
    const FNamedValue* const Now = Run.FindValue(Value);
    const float Wanted = FMath::Clamp(Now != nullptr ? Now->Number.X : 1.0f, 0.0f, 1.0f);
    float& Share = Run.GetMemory().Time;
    if (Run.IsNew() || Smooth <= 0.0f)
    {
        Share = Wanted;
    }
    const float Way = Run.GetSeconds() / FMath::Max(Smooth, 0.001f);
    Share += FMath::Clamp(Wanted - Share, -Way, Way);

    // It starts and ends slowly
    return FMath::Clamp(Most, 0.0f, 1.0f) * (Now != nullptr && Now->Kind == EValueKind::Number ? Share : Share * Share * (3.0f - 2.0f * Share));
}

FString FPoseShare::GetText() const
{
    const FString Part = Most != 1.0f ? FString::Format("{:.0f} %", Most * 100.0f) : FString();
    if (Value.IsEmpty())
    {
        return Part;
    }
    return FString::Format("{}{}by {}", Part, Part.IsEmpty() ? "" : " ", Value);
}

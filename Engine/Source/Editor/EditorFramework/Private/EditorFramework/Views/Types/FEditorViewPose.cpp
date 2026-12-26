#include "EditorFramework/Views/Types/FEditorViewPose.h"

FVector FEditorViewPose::GetForward() const
{
    switch (View)
    {
    case EEditorView::Top:         return FVector(0.0f, 0.0f, -1.0f);
    case EEditorView::Bottom:      return FVector(0.0f, 0.0f, 1.0f);
    case EEditorView::Front:       return FVector(1.0f, 0.0f, 0.0f);
    case EEditorView::Back:        return FVector(-1.0f, 0.0f, 0.0f);
    case EEditorView::Right:       return FVector(0.0f, -1.0f, 0.0f);
    case EEditorView::Left:        return FVector(0.0f, 1.0f, 0.0f);
    case EEditorView::Perspective: break;
    }
    const float YawRadians = LMathLibrary::DegreesToRadians(Yaw);
    const float PitchRadians = LMathLibrary::DegreesToRadians(Pitch);
    return FVector(LMathLibrary::Cos(PitchRadians) * LMathLibrary::Cos(YawRadians), LMathLibrary::Cos(PitchRadians) * LMathLibrary::Sin(YawRadians),
        -LMathLibrary::Sin(PitchRadians));
}

FVector FEditorViewPose::GetRight() const
{
    switch (View)
    {
    case EEditorView::Top:         return FVector(0.0f, 1.0f, 0.0f);
    case EEditorView::Bottom:      return FVector(0.0f, -1.0f, 0.0f);
    case EEditorView::Front:       return FVector(0.0f, 1.0f, 0.0f);
    case EEditorView::Back:        return FVector(0.0f, -1.0f, 0.0f);
    case EEditorView::Right:       return FVector(1.0f, 0.0f, 0.0f);
    case EEditorView::Left:        return FVector(-1.0f, 0.0f, 0.0f);
    case EEditorView::Perspective: break;
    }
    // Level with the ground whatever the pitch, so the view never rolls
    const float YawRadians = LMathLibrary::DegreesToRadians(Yaw);
    return FVector(-LMathLibrary::Sin(YawRadians), LMathLibrary::Cos(YawRadians), 0.0f);
}

FVector FEditorViewPose::GetUp() const
{
    switch (View)
    {
    case EEditorView::Top:         return FVector(1.0f, 0.0f, 0.0f);
    case EEditorView::Bottom:      return FVector(1.0f, 0.0f, 0.0f);
    case EEditorView::Perspective: break;
    default:                       return FVector(0.0f, 0.0f, 1.0f);
    }
    return FVector::CrossProduct(GetForward(), GetRight());
}

FVector FEditorViewPose::GetEye() const
{
    return IsOrthographic() ? Target : Target - GetForward() * Distance;
}

FQuat FEditorViewPose::GetRotation() const
{
    // The rotation matrix whose columns are forward, right and up, as a quaternion
    const FVector Forward = GetForward();
    const FVector Right = GetRight();
    const FVector Up = GetUp();
    const float M00 = Forward.X, M10 = Forward.Y, M20 = Forward.Z;
    const float M01 = Right.X, M11 = Right.Y, M21 = Right.Z;
    const float M02 = Up.X, M12 = Up.Y, M22 = Up.Z;
    const float Trace = M00 + M11 + M22;
    if (Trace > 0.0f)
    {
        const float S = LMathLibrary::Sqrt(Trace + 1.0f) * 2.0f;
        return FQuat((M21 - M12) / S, (M02 - M20) / S, (M10 - M01) / S, 0.25f * S).GetNormalized();
    }
    if (M00 > M11 && M00 > M22)
    {
        const float S = LMathLibrary::Sqrt(1.0f + M00 - M11 - M22) * 2.0f;
        return FQuat(0.25f * S, (M01 + M10) / S, (M02 + M20) / S, (M21 - M12) / S).GetNormalized();
    }
    if (M11 > M22)
    {
        const float S = LMathLibrary::Sqrt(1.0f + M11 - M00 - M22) * 2.0f;
        return FQuat((M01 + M10) / S, 0.25f * S, (M12 + M21) / S, (M02 - M20) / S).GetNormalized();
    }
    const float S = LMathLibrary::Sqrt(1.0f + M22 - M00 - M11) * 2.0f;
    return FQuat((M02 + M20) / S, (M12 + M21) / S, 0.25f * S, (M10 - M01) / S).GetNormalized();
}

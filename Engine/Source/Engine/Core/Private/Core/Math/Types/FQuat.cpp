#include "Core/Math/Types/FQuat.h"

FQuat FQuat::FromAxisAngle(const FVector& Axis, float Radians)
{
    const float Half = Radians * 0.5f;
    const float Sin = LMathLibrary::Sin(Half);
    return FQuat(Axis.X * Sin, Axis.Y * Sin, Axis.Z * Sin, LMathLibrary::Cos(Half));
}

FQuat FQuat::FromTo(const FVector& From, const FVector& To)
{
    // The rotation half way between the two, found without trigonometry
    const float Dot = FVector::DotProduct(From, To);
    if (Dot < -0.9999f)
    {
        const FVector Across = FVector::CrossProduct(FVector::Right(), From);
        const FVector Axis = Across.IsNearlyZero() ? FVector::CrossProduct(From, FVector::Forward()) : Across;
        return FromAxisAngle(Axis.GetSafeNormal(), LMathLibrary::Pi);
    }
    const FVector Cross = FVector::CrossProduct(From, To);
    return FQuat(Cross.X, Cross.Y, Cross.Z, 1.0f + Dot).GetNormalized();
}

FQuat FQuat::operator*(const FQuat& Other) const
{
    return FQuat(
        W * Other.X + X * Other.W + Y * Other.Z - Z * Other.Y,
        W * Other.Y - X * Other.Z + Y * Other.W + Z * Other.X,
        W * Other.Z + X * Other.Y - Y * Other.X + Z * Other.W,
        W * Other.W - X * Other.X - Y * Other.Y - Z * Other.Z);
}

FVector FQuat::RotateVector(const FVector& Vector) const
{
    // V' = V + 2W(Q x V) + Q x (2(Q x V)), with Q the axis part
    const FVector Axis = FVector(X, Y, Z);
    const FVector Twice = FVector::CrossProduct(Axis, Vector) * 2.0f;
    return Vector + Twice * W + FVector::CrossProduct(Axis, Twice);
}

FQuat FQuat::GetNormalized() const
{
    const float SquaredLength = X * X + Y * Y + Z * Z + W * W;
    if (SquaredLength <= LMathLibrary::SmallNumber)
    {
        return Identity();
    }
    const float Scale = 1.0f / LMathLibrary::Sqrt(SquaredLength);
    return FQuat(X * Scale, Y * Scale, Z * Scale, W * Scale);
}

FQuat FQuat::GetYawOnly() const
{
    FRotator YawOnly;
    YawOnly.Pitch = 0.0f;
    YawOnly.Yaw = ToRotator().Yaw;
    YawOnly.Roll = 0.0f;
    return YawOnly.ToQuat();
}

FRotator FQuat::ToRotator() const
{
    // Near straight up or down, yaw and roll turn about the same axis; all of it goes to yaw
    static constexpr float SingularityThreshold = 0.4999995f;
    const float SingularityTest = Z * X - W * Y;
    const float YawY = 2.0f * (W * Z + X * Y);
    const float YawX = 1.0f - 2.0f * (Y * Y + Z * Z);
    const float Yaw = LMathLibrary::RadiansToDegrees(LMathLibrary::Atan2(YawY, YawX));

    if (SingularityTest < -SingularityThreshold)
    {
        return FRotator(-90.0f, Yaw, FRotator::NormalizeAxis(-Yaw - 2.0f * LMathLibrary::RadiansToDegrees(LMathLibrary::Atan2(X, W))));
    }
    if (SingularityTest > SingularityThreshold)
    {
        return FRotator(90.0f, Yaw, FRotator::NormalizeAxis(Yaw - 2.0f * LMathLibrary::RadiansToDegrees(LMathLibrary::Atan2(X, W))));
    }
    const float Pitch = LMathLibrary::RadiansToDegrees(LMathLibrary::Asin(LMathLibrary::Clamp(2.0f * SingularityTest, -1.0f, 1.0f)));
    const float Roll = LMathLibrary::RadiansToDegrees(LMathLibrary::Atan2(-2.0f * (W * X + Y * Z), 1.0f - 2.0f * (X * X + Y * Y)));
    return FRotator(Pitch, Yaw, Roll);
}

FQuat FQuat::Slerp(const FQuat& A, const FQuat& B, float Alpha)
{
    // q and -q are the same rotation; take the one nearer A, for the shorter arc
    float Cosine = A.X * B.X + A.Y * B.Y + A.Z * B.Z + A.W * B.W;
    FQuat Target = B;
    if (Cosine < 0.0f)
    {
        Cosine = -Cosine;
        Target = FQuat(-B.X, -B.Y, -B.Z, -B.W);
    }

    // Almost the same rotation: a straight blend is exact enough and avoids dividing by zero
    float FromA = 1.0f - Alpha;
    float FromB = Alpha;
    if (Cosine < 0.9999f)
    {
        const float Angle = LMathLibrary::Acos(Cosine);
        const float SinAngle = LMathLibrary::Sin(Angle);
        FromA = LMathLibrary::Sin((1.0f - Alpha) * Angle) / SinAngle;
        FromB = LMathLibrary::Sin(Alpha * Angle) / SinAngle;
    }
    return FQuat(A.X * FromA + Target.X * FromB, A.Y * FromA + Target.Y * FromB, A.Z * FromA + Target.Z * FromB, A.W * FromA + Target.W * FromB).GetNormalized();
}

bool FQuat::Equals(const FQuat& Other, float Tolerance) const
{
    // q and -q are the same rotation
    const bool bSame = LMathLibrary::IsNearlyEqual(X, Other.X, Tolerance) && LMathLibrary::IsNearlyEqual(Y, Other.Y, Tolerance) && LMathLibrary::IsNearlyEqual(Z, Other.Z, Tolerance) && LMathLibrary::IsNearlyEqual(W, Other.W, Tolerance);
    const bool bNegated = LMathLibrary::IsNearlyEqual(X, -Other.X, Tolerance) && LMathLibrary::IsNearlyEqual(Y, -Other.Y, Tolerance) && LMathLibrary::IsNearlyEqual(Z, -Other.Z, Tolerance) && LMathLibrary::IsNearlyEqual(W, -Other.W, Tolerance);
    return bSame || bNegated;
}

FQuat FQuat::FromAxes(const FVector& X, const FVector& Y, const FVector& Z)
{
    // From the rotation matrix whose columns are the axes, by its largest diagonal term for precision
    const float Trace = X.X + Y.Y + Z.Z;
    FQuat Rotation;
    if (Trace > 0.0f)
    {
        const float S = LMathLibrary::Sqrt(Trace + 1.0f) * 2.0f;
        Rotation = FQuat((Y.Z - Z.Y) / S, (Z.X - X.Z) / S, (X.Y - Y.X) / S, 0.25f * S);
    }
    else if (X.X > Y.Y && X.X > Z.Z)
    {
        const float S = LMathLibrary::Sqrt(1.0f + X.X - Y.Y - Z.Z) * 2.0f;
        Rotation = FQuat(0.25f * S, (Y.X + X.Y) / S, (Z.X + X.Z) / S, (Y.Z - Z.Y) / S);
    }
    else if (Y.Y > Z.Z)
    {
        const float S = LMathLibrary::Sqrt(1.0f + Y.Y - X.X - Z.Z) * 2.0f;
        Rotation = FQuat((Y.X + X.Y) / S, 0.25f * S, (Z.Y + Y.Z) / S, (Z.X - X.Z) / S);
    }
    else
    {
        const float S = LMathLibrary::Sqrt(1.0f + Z.Z - X.X - Y.Y) * 2.0f;
        Rotation = FQuat((Z.X + X.Z) / S, (Z.Y + Y.Z) / S, 0.25f * S, (X.Y - Y.X) / S);
    }
    return Rotation.GetNormalized();
}

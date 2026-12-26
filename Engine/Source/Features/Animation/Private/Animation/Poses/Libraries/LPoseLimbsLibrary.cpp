#include "Animation/Poses/Libraries/LPoseLimbsLibrary.h"

#include "Assets/Meshes/Libraries/LMeshPosesLibrary.h"

// Shorter than this is nothing, in centimeters
static constexpr float Tiny = 0.001f;

// How far out of the straight line the joint has to be, as a part of the first bone, for a limb to have a bend
static constexpr float LeastBend = 0.02f;

/** What of Way goes beside the unit Along */
static FVector GetBeside(const FVector& Way, const FVector& Along)
{
    return Way - Along * FVector::DotProduct(Way, Along);
}

/** The way that the joint goes for a limb that points along the unit Way */
static FVector FindBend(const FVector& First, const FVector& Whole, const FVector& Way, const FVector& Bend)
{
    const float Least = First.Length() * LeastBend;
    if (const FVector Wanted = GetBeside(Bend, Way); Bend.Length() > Tiny && Wanted.Length() > Bend.Length() * LeastBend)
    {
        return Wanted.GetSafeNormal();
    }
    if (Whole.Length() > Tiny)
    {
        const FVector Line = Whole.GetSafeNormal();
        if (const FVector Now = GetBeside(First, Line); Now.Length() > Least)
        {
            return GetBeside(FQuat::FromTo(Line, Way).RotateVector(Now), Way).GetSafeNormal();
        }
    }

    // A straight limb has none, so the joint stays as near to where it was as it can
    for (const FVector& Other : {First, FVector::Up(), FVector::Forward()})
    {
        if (const FVector Beside = GetBeside(Other, Way); Beside.Length() > Other.Length() * LeastBend)
        {
            return Beside.GetSafeNormal();
        }
    }
    return FVector::Right();
}

void LPoseLimbsLibrary::Reach(const FMeshData& Mesh, TArray<FTransform>& Pose, int32 End, const FVector& Target, const FVector& Bend)
{
    const int32 Joint = Mesh.Nodes.IsValidIndex(End) ? Mesh.Nodes[End].Parent : IndexNone;
    const int32 Root = Joint != IndexNone ? Mesh.Nodes[Joint].Parent : IndexNone;
    if (Root == IndexNone)
    {
        return;
    }
    const FTransform RootPlace = LMeshPosesLibrary::GetNodePlace(Mesh, Pose, Root);
    const FTransform JointPlace = LMeshPosesLibrary::GetNodePlace(Mesh, Pose, Joint);
    const FTransform EndPlace = LMeshPosesLibrary::GetNodePlace(Mesh, Pose, End);
    const FVector First = JointPlace.Location - RootPlace.Location;
    const FVector Second = EndPlace.Location - JointPlace.Location;
    const FVector ToTarget = Target - RootPlace.Location;
    const float FirstLength = First.Length();
    const float SecondLength = Second.Length();
    if (FirstLength < Tiny || SecondLength < Tiny || ToTarget.Length() < Tiny)
    {
        return;
    }

    // Where the joint and the end come to lie, seen from the root: two sides and the third one give the triangle
    const FVector Way = ToTarget.GetSafeNormal();
    const float Away = LMathLibrary::Clamp(ToTarget.Length(), LMathLibrary::Max(LMathLibrary::Abs(FirstLength - SecondLength), Tiny), FirstLength + SecondLength);
    const float Cos = LMathLibrary::Clamp((FirstLength * FirstLength + Away * Away - SecondLength * SecondLength) / (2.0f * FirstLength * Away), -1.0f, 1.0f);
    const float Sin = LMathLibrary::Sqrt(1.0f - Cos * Cos);
    const FVector NewFirst = (Way * Cos + FindBend(First, EndPlace.Location - RootPlace.Location, Way, Bend) * Sin) * FirstLength;
    const FVector NewSecond = Way * Away - NewFirst;

    const FQuat FirstTurn = FQuat::FromTo(First.GetSafeNormal(), NewFirst.GetSafeNormal());
    const FQuat SecondTurn = FQuat::FromTo(FirstTurn.RotateVector(Second).GetSafeNormal(), NewSecond.GetSafeNormal());
    const FQuat RootNow = FirstTurn * RootPlace.Rotation;
    const FQuat JointNow = SecondTurn * FirstTurn * JointPlace.Rotation;
    const int32 Above = Mesh.Nodes[Root].Parent;
    const FQuat AboveNow = Above != IndexNone ? LMeshPosesLibrary::GetNodePlace(Mesh, Pose, Above).Rotation : FQuat::Identity();
    Pose[Root].Rotation = (AboveNow.Inverse() * RootNow).GetNormalized();
    Pose[Joint].Rotation = (RootNow.Inverse() * JointNow).GetNormalized();
    Pose[End].Rotation = (JointNow.Inverse() * EndPlace.Rotation).GetNormalized();
}

#include "World/Debug/Libraries/LDrawDebugLibrary.h"

#include "World/Debug/Libraries/LDebugLinesLibrary.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Objects/MWorld.h"

// The colors of the kinds of shape, where neither the call nor its category has one
static constexpr FColor LineColor = FColor::FromHex(0xFFD23F);
static constexpr FColor ArrowColor = FColor::FromHex(0x35D0FF);
static constexpr FColor PointColor = FColor::FromHex(0xC77DFF);
static constexpr FColor TraceColor = FColor::FromHex(0xFF5A5F);
static constexpr FColor SphereColor = FColor::FromHex(0x3DDC84);
static constexpr FColor BoxColor = FColor::FromHex(0xFF9F1C);
static constexpr FColor CapsuleColor = FColor::FromHex(0x4D9BFF);

// How large the dot where a trace hit is, as many times the width of its line
static constexpr float TraceDotSize = 4.0f;

void LDrawDebugLibrary::Line(MWorld& World, const FVector& From, const FVector& To, const FDebugStyle& Style)
{
    if (SDebugDrawSubsystem* const Keeper = FindKeeper(World, Style))
    {
        TArray<FDebugShape> Parts;
        LDebugLinesLibrary::AddLine(Parts, GetColor(*Keeper, Style, LineColor), From, To, GetThickness(Style));
        Keep(*Keeper, Style, MoveTemp(Parts));
    }
}

void LDrawDebugLibrary::Arrow(MWorld& World, const FVector& From, const FVector& To, const FDebugStyle& Style)
{
    if (SDebugDrawSubsystem* const Keeper = FindKeeper(World, Style))
    {
        TArray<FDebugShape> Parts;
        LDebugLinesLibrary::AddArrow(Parts, GetColor(*Keeper, Style, ArrowColor), From, To,
            Style.Thickness.Get(LDebugLinesLibrary::ArrowThickness), Style.Head);
        Keep(*Keeper, Style, MoveTemp(Parts));
    }
}

void LDrawDebugLibrary::Point(MWorld& World, const FVector& At, const FDebugStyle& Style)
{
    if (SDebugDrawSubsystem* const Keeper = FindKeeper(World, Style))
    {
        TArray<FDebugShape> Parts;
        LDebugLinesLibrary::AddPoint(Parts, GetColor(*Keeper, Style, PointColor), At, Style.PointSize);
        Keep(*Keeper, Style, MoveTemp(Parts));
    }
}

void LDrawDebugLibrary::Trace(
    MWorld& World, const FVector& From, const FVector& To, const FDebugTraceHit& Hit, const FDebugStyle& Style)
{
    if (SDebugDrawSubsystem* const Keeper = FindKeeper(World, Style))
    {
        TArray<FDebugShape> Parts;
        const FColor Color = GetColor(*Keeper, Style, TraceColor);
        const float Thickness = GetThickness(Style);
        if (Hit.bHit)
        {
            // What the trace did not reach is faint, so the hit stands out
            const float Opacity = LMathLibrary::Clamp(Style.RestOpacity, 0.0f, 1.0f);
            const FColor Rest = Color.WithAlpha(static_cast<uint8>(Opacity * static_cast<float>(Color.A)));
            LDebugLinesLibrary::AddLine(Parts, Rest, Hit.Point, To, Thickness);

            // The arrow is as much thicker than the line as arrows are where nothing is asked for
            LDebugLinesLibrary::AddArrow(Parts, Color, Hit.Point, Hit.Point + Hit.Normal * Style.NormalLength,
                Thickness * (LDebugLinesLibrary::ArrowThickness / LDebugLinesLibrary::DefaultThickness), Style.Head);
            LDebugLinesLibrary::AddPoint(Parts, Color, Hit.Point, Thickness * TraceDotSize);
        }
        LDebugLinesLibrary::AddLine(Parts, Color, From, Hit.bHit ? Hit.Point : To, Thickness);
        Keep(*Keeper, Style, MoveTemp(Parts));
    }
}

void LDrawDebugLibrary::Circle(MWorld& World, const FVector& Center, const FVector& Facing, float Radius, const FDebugStyle& Style)
{
    if (SDebugDrawSubsystem* const Keeper = FindKeeper(World, Style))
    {
        TArray<FDebugShape> Parts;
        const FVector Other = LMathLibrary::Abs(Facing.Z) < 0.9f * Facing.Length() ? FVector::Up() : FVector::Forward();
        const FVector Side = FVector::CrossProduct(Facing, Other).GetSafeNormal();
        LDebugLinesLibrary::AddCircle(Parts, GetColor(*Keeper, Style, LineColor), Center, Side,
            FVector::CrossProduct(Facing, Side).GetSafeNormal(), Radius, GetThickness(Style), Style.Segments);
        Keep(*Keeper, Style, MoveTemp(Parts));
    }
}

void LDrawDebugLibrary::Sphere(MWorld& World, const FVector& Center, float Radius, const FDebugStyle& Style)
{
    if (SDebugDrawSubsystem* const Keeper = FindKeeper(World, Style))
    {
        TArray<FDebugShape> Parts;
        LDebugLinesLibrary::AddSphere(Parts, GetColor(*Keeper, Style, SphereColor), Center, FQuat::Identity(), Radius,
            GetThickness(Style), Style.Segments);
        Keep(*Keeper, Style, MoveTemp(Parts));
    }
}

void LDrawDebugLibrary::Box(
    MWorld& World, const FVector& Center, const FVector& Size, const FQuat& Rotation, const FDebugStyle& Style)
{
    if (SDebugDrawSubsystem* const Keeper = FindKeeper(World, Style))
    {
        TArray<FDebugShape> Parts;
        LDebugLinesLibrary::AddBox(Parts, GetColor(*Keeper, Style, BoxColor), Center, Size, Rotation, GetThickness(Style));
        Keep(*Keeper, Style, MoveTemp(Parts));
    }
}

void LDrawDebugLibrary::Capsule(
    MWorld& World, const FVector& Start, const FVector& End, float Radius, const FDebugStyle& Style)
{
    if (SDebugDrawSubsystem* const Keeper = FindKeeper(World, Style))
    {
        TArray<FDebugShape> Parts;
        LDebugLinesLibrary::AddCapsule(Parts, GetColor(*Keeper, Style, CapsuleColor), Start, End, FQuat::Identity(), Radius,
            GetThickness(Style), Style.Segments);
        Keep(*Keeper, Style, MoveTemp(Parts));
    }
}

void LDrawDebugLibrary::Text(MWorld& World, const FVector& At, FStringView Words, const FDebugStyle& Style)
{
    if (SDebugDrawSubsystem* const Keeper = FindKeeper(World, Style))
    {
        FDebugShape Shape;
        Shape.Type = EDebugShape::Text;
        Shape.From = At;
        Shape.Text = FString(Words);
        Keep2D(*Keeper, Style, MoveTemp(Shape), FColor::White());
    }
}

void LDrawDebugLibrary::Line2D(MWorld& World, const FVector& From, const FVector& To, const FDebugStyle& Style)
{
    if (SDebugDrawSubsystem* const Keeper = FindKeeper(World, Style))
    {
        FDebugShape Shape;
        Shape.Type = EDebugShape::Line;
        Shape.From = From;
        Shape.To = To;
        Keep2D(*Keeper, Style, MoveTemp(Shape), LineColor);
    }
}

void LDrawDebugLibrary::Circle2D(MWorld& World, const FVector& Center, float Radius, const FDebugStyle& Style)
{
    if (SDebugDrawSubsystem* const Keeper = FindKeeper(World, Style))
    {
        FDebugShape Shape;
        Shape.Type = EDebugShape::Circle;
        Shape.From = Center;
        Shape.Radius = Radius;
        Keep2D(*Keeper, Style, MoveTemp(Shape), LineColor);
    }
}

void LDrawDebugLibrary::Box2D(
    MWorld& World, const FVector& Center, FVector2 Size, const FQuat& Rotation, const FDebugStyle& Style)
{
    if (SDebugDrawSubsystem* const Keeper = FindKeeper(World, Style))
    {
        FDebugShape Shape;
        Shape.Type = EDebugShape::Box;
        Shape.From = Center;
        Shape.Size = Size;
        Shape.Rotation = Rotation;
        Keep2D(*Keeper, Style, MoveTemp(Shape), BoxColor);
    }
}

SDebugDrawSubsystem* LDrawDebugLibrary::FindKeeper(MWorld& World, const FDebugStyle& Style)
{
    if (ENGINE_BUILD_SHIPPING)
    {
        return nullptr;
    }
    SDebugDrawSubsystem* const Keeper = World.FindSubsystem<SDebugDrawSubsystem>();
    return Keeper != nullptr && (Style.Category.IsEmpty() || Keeper->IsShown(Style.Category)) ? Keeper : nullptr;
}

FColor LDrawDebugLibrary::GetColor(const SDebugDrawSubsystem& Keeper, const FDebugStyle& Style, FColor Usual)
{
    const FDebugCategory* const Found = Style.Category.IsEmpty() ? nullptr : Keeper.FindCategory(Style.Category);
    return Style.Color.Get(Found != nullptr ? Found->Color : Usual);
}

float LDrawDebugLibrary::GetThickness(const FDebugStyle& Style)
{
    return Style.Thickness.Get(LDebugLinesLibrary::DefaultThickness);
}

void LDrawDebugLibrary::Keep(SDebugDrawSubsystem& Keeper, const FDebugStyle& Style, TArray<FDebugShape> Parts)
{
    for (FDebugShape& Each : Parts)
    {
        Each.bOnTop = Style.bOnTop;
        Each.SecondsLeft = Style.Seconds;
        Keeper.AddShape(MoveTemp(Each));
    }
}

void LDrawDebugLibrary::Keep2D(SDebugDrawSubsystem& Keeper, const FDebugStyle& Style, FDebugShape Shape, FColor Usual)
{
    Shape.Color = GetColor(Keeper, Style, Usual);
    Shape.Thickness = GetThickness(Style);
    Shape.SecondsLeft = Style.Seconds;
    Keeper.AddShape(MoveTemp(Shape));
}

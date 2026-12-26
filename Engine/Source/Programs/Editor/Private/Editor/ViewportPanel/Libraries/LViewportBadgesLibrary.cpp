#include "Editor/ViewportPanel/Libraries/LViewportBadgesLibrary.h"

#include "UI/Libraries/LUILibrary.h"

#include <cfloat>

// How wide a badge's picture is in its own units
static constexpr float BadgeUnits = 28.0f;

FImage LViewportBadgesLibrary::MakeBadgeImage(EBadgePicture Picture, int32 Size)
{
    FImage Image;
    Image.Width = Size;
    Image.Height = Size;
    Image.Pixels.SetNum(Size * Size * 4);

    // The selection's ring: white, so the accent it is drawn in shows as it is
    if (Picture == EBadgePicture::Ring)
    {
        PaintBadge(Image, FColor::White(), Outline(Circle(FVector2(0.0f, 0.0f), 12.0f), 2.0f));
        return Image;
    }

    // A dark disc in a light ring, 12 units across from its middle, in its entity's color
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FColor Light = Colors.EntityOther;
    const FColor Warm = Colors.EntityLight;
    const FColor Lens = Colors.EntityCamera;
    PaintBadge(Image, FColor::FromHex(0x16181C).WithAlpha(200), Circle(FVector2(0.0f, 0.0f), 12.0f));
    PaintBadge(Image, Light, Outline(Circle(FVector2(0.0f, 0.0f), 12.0f), 0.9f));
    switch (Picture)
    {
    case EBadgePicture::Sun:
        // A disc with eight rays
        PaintBadge(Image, Warm, Circle(FVector2(0.0f, 0.0f), 3.5f));
        for (int32 Ray = 0; Ray < 8; ++Ray)
        {
            const FVector2 Direction = FVector2::FromAngle(LMathLibrary::Pi * 0.25f * static_cast<float>(Ray));
            PaintBadge(Image, Warm, Segment(Direction * 5.5f, Direction * 7.5f, 1.5f));
        }
        break;
    case EBadgePicture::Sky:
        // A cloud: three round tops on a flat base
        PaintBadge(Image, Warm, Circle(FVector2(-3.5f, 1.0f), 3.0f));
        PaintBadge(Image, Warm, Circle(FVector2(0.5f, -1.0f), 4.0f));
        PaintBadge(Image, Warm, Circle(FVector2(4.0f, 1.5f), 2.5f));
        PaintBadge(Image, Warm, Box(FVector2(-3.5f, 1.0f), FVector2(4.0f, 4.0f)));
        break;
    case EBadgePicture::Point:
        // A bulb on a small base
        PaintBadge(Image, Warm, Circle(FVector2(0.0f, -1.5f), 4.5f));
        PaintBadge(Image, Light, Box(FVector2(-2.0f, 3.5f), FVector2(2.0f, 6.0f)));
        break;
    case EBadgePicture::Spot:
        // A lamp head with its beam widening below
        PaintBadge(Image, Light, Box(FVector2(-2.5f, -6.5f), FVector2(2.5f, -3.0f)));
        PaintBadge(Image, Warm, Convex({FVector2(-2.5f, -3.0f), FVector2(2.5f, -3.0f), FVector2(6.0f, 6.0f), FVector2(-6.0f, 6.0f)}));
        break;
    case EBadgePicture::Camera:
        // A body with a lens in front
        PaintBadge(Image, Lens, Outline(Box(FVector2(-6.0f, -3.5f), FVector2(2.0f, 3.5f)), 0.75f));
        PaintBadge(Image, Lens, Convex({FVector2(2.0f, 0.0f), FVector2(6.5f, -3.0f), FVector2(6.5f, 3.0f)}));
        break;
    case EBadgePicture::Ring:
    case EBadgePicture::Count:
        break;
    }
    return Image;
}

LViewportBadgesLibrary::FShape LViewportBadgesLibrary::Circle(FVector2 Center, float Radius)
{
    return [Center, Radius](FVector2 Point)
    {
        return (Point - Center).Length() - Radius;
    };
}

LViewportBadgesLibrary::FShape LViewportBadgesLibrary::Box(FVector2 Min, FVector2 Max)
{
    return [Min, Max](FVector2 Point)
    {
        const FVector2 Half = (Max - Min) * 0.5f;
        const FVector2 Offset = Point - (Min + Max) * 0.5f;
        const FVector2 Outside = FVector2(LMathLibrary::Abs(Offset.X) - Half.X, LMathLibrary::Abs(Offset.Y) - Half.Y);
        return FVector2(LMathLibrary::Max(Outside.X, 0.0f), LMathLibrary::Max(Outside.Y, 0.0f)).Length()
            + LMathLibrary::Min(LMathLibrary::Max(Outside.X, Outside.Y), 0.0f);
    };
}

LViewportBadgesLibrary::FShape LViewportBadgesLibrary::Segment(FVector2 From, FVector2 To, float Width)
{
    return [From, To, Width](FVector2 Point)
    {
        const FVector2 Along = To - From;
        const float Part = LMathLibrary::Clamp(FVector2::DotProduct(Point - From, Along) / LMathLibrary::Max(Along.LengthSquared(), 1.0e-6f), 0.0f, 1.0f);
        return (Point - From - Along * Part).Length() - Width * 0.5f;
    };
}

LViewportBadgesLibrary::FShape LViewportBadgesLibrary::Convex(TArray<FVector2> Corners)
{
    // The corners may go either way round
    float Area = 0.0f;
    for (int32 Index = 0; Index < Corners.Num(); ++Index)
    {
        const FVector2 A = Corners[Index];
        const FVector2 B = Corners[(Index + 1) % Corners.Num()];
        Area += A.X * B.Y - B.X * A.Y;
    }
    const float Turn = Area >= 0.0f ? 1.0f : -1.0f;

    // The farthest the point is outside any edge
    return [Corners = MoveTemp(Corners), Turn](FVector2 Point)
    {
        float Distance = -FLT_MAX;
        for (int32 Index = 0; Index < Corners.Num(); ++Index)
        {
            const FVector2 A = Corners[Index];
            const FVector2 Edge = Corners[(Index + 1) % Corners.Num()] - A;
            const FVector2 Offset = Point - A;
            Distance = LMathLibrary::Max(Distance, -Turn * (Edge.X * Offset.Y - Edge.Y * Offset.X) / LMathLibrary::Max(Edge.Length(), 1.0e-6f));
        }
        return Distance;
    };
}

LViewportBadgesLibrary::FShape LViewportBadgesLibrary::Outline(FShape Shape, float HalfWidth)
{
    return [Shape = MoveTemp(Shape), HalfWidth](FVector2 Point)
    {
        return LMathLibrary::Abs(Shape(Point)) - HalfWidth;
    };
}

void LViewportBadgesLibrary::PaintBadge(FImage& Image, FColor Color, const FShape& Distance)
{
    // The image spans 28 units, the disc and ring with room to blend
    const float UnitsPerPixel = BadgeUnits / static_cast<float>(LMathLibrary::Max(Image.Width, 1));
    for (int32 Y = 0; Y < Image.Height; ++Y)
    {
        for (int32 X = 0; X < Image.Width; ++X)
        {
            const FVector2 Point = FVector2((static_cast<float>(X) + 0.5f) * UnitsPerPixel - BadgeUnits * 0.5f,
                (static_cast<float>(Y) + 0.5f) * UnitsPerPixel - BadgeUnits * 0.5f);
            const float Coverage = LMathLibrary::Clamp(0.5f - Distance(Point) / UnitsPerPixel, 0.0f, 1.0f);
            if (Coverage <= 0.0f)
            {
                continue;
            }

            // Over what is there, in straight alpha
            uint8* const Pixel = &Image.Pixels[(Y * Image.Width + X) * 4];
            const float Alpha = static_cast<float>(Color.A) / 255.0f * Coverage;
            const float Below = static_cast<float>(Pixel[3]) / 255.0f * (1.0f - Alpha);
            const float Total = Alpha + Below;
            const uint8 Channels[] = {Color.R, Color.G, Color.B};
            for (int32 Channel = 0; Channel < 3; ++Channel)
            {
                const float Mixed =
                    (static_cast<float>(Channels[Channel]) * Alpha + static_cast<float>(Pixel[Channel]) * Below)
                    / LMathLibrary::Max(Total, 1.0e-6f);
                Pixel[Channel] = static_cast<uint8>(LMathLibrary::Clamp(Mixed + 0.5f, 0.0f, 255.0f));
            }
            Pixel[3] = static_cast<uint8>(LMathLibrary::Clamp(Total * 255.0f + 0.5f, 0.0f, 255.0f));
        }
    }
}

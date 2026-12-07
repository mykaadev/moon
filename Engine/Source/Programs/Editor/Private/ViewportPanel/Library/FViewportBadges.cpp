#include "ViewportPanel/Library/FViewportBadges.h"

#include <cfloat>

// How wide a badge's picture is in its own units: a disc 24 across, its ring, and room to blend their edge
static constexpr float BadgeUnits = 28.0f;

FImage FViewportBadges::MakeBadgeImage(EBadgePicture Picture, int32 Size)
{
    FImage Image{.Width = Size, .Height = Size};
    Image.Pixels.SetNum(Size * Size * 4);

    // Distances to each part, in the badge's own units: the disc is 12 units across from its middle
    const auto Circle = [](FVector2 Center, float Radius)
    {
        return [Center, Radius](FVector2 Point)
        {
            return (Point - Center).Length() - Radius;
        };
    };
    const auto Box = [](FVector2 Min, FVector2 Max)
    {
        return [Min, Max](FVector2 Point)
        {
            const FVector2 Half = (Max - Min) * 0.5f;
            const FVector2 Offset = Point - (Min + Max) * 0.5f;
            const FVector2 Outside{FMath::Abs(Offset.X) - Half.X, FMath::Abs(Offset.Y) - Half.Y};
            return FVector2{FMath::Max(Outside.X, 0.0f), FMath::Max(Outside.Y, 0.0f)}.Length() + FMath::Min(FMath::Max(Outside.X, Outside.Y), 0.0f);
        };
    };
    const auto Segment = [](FVector2 From, FVector2 To, float Width)
    {
        return [From, To, Width](FVector2 Point)
        {
            const FVector2 Along = To - From;
            const float Part = FMath::Clamp(FVector2::DotProduct(Point - From, Along) / FMath::Max(Along.LengthSquared(), 1.0e-6f), 0.0f, 1.0f);
            return (Point - From - Along * Part).Length() - Width * 0.5f;
        };
    };
    const auto Convex = [](TArray<FVector2> Corners)
    {
        return [Corners](FVector2 Point)
        {
            // The farthest the point is outside any edge; the corners may go either way round
            float Area = 0.0f;
            for (int32 Index = 0; Index < Corners.Num(); ++Index)
            {
                const FVector2 A = Corners[Index];
                const FVector2 B = Corners[(Index + 1) % Corners.Num()];
                Area += A.X * B.Y - B.X * A.Y;
            }
            const float Turn = Area >= 0.0f ? 1.0f : -1.0f;
            float Distance = -FLT_MAX;
            for (int32 Index = 0; Index < Corners.Num(); ++Index)
            {
                const FVector2 A = Corners[Index];
                const FVector2 Edge = Corners[(Index + 1) % Corners.Num()] - A;
                const FVector2 Offset = Point - A;
                Distance = FMath::Max(Distance, -Turn * (Edge.X * Offset.Y - Edge.Y * Offset.X) / FMath::Max(Edge.Length(), 1.0e-6f));
            }
            return Distance;
        };
    };

    // A dark disc in a light ring, which the selection's tint colors
    const FColor Light = FColor::FromHex(0xC5CAD3);
    const FColor Warm = FColor::FromHex(0xF2CC8F);
    PaintBadge(Image, FColor::FromHex(0x16181C).WithAlpha(200), Circle({0.0f, 0.0f}, 12.0f));
    PaintBadge(Image, Light, [](FVector2 Point)
    { return FMath::Abs(Point.Length() - 12.0f) - 0.9f; });
    switch (Picture)
    {
    case EBadgePicture::Sun:
        // A disc with eight rays
        PaintBadge(Image, Warm, Circle({0.0f, 0.0f}, 3.5f));
        for (int32 Ray = 0; Ray < 8; ++Ray)
        {
            const FVector2 Direction = FVector2::FromAngle(FMath::Pi * 0.25f * static_cast<float>(Ray));
            PaintBadge(Image, Warm, Segment(Direction * 5.5f, Direction * 7.5f, 1.5f));
        }
        break;
    case EBadgePicture::Sky:
        // A cloud: three round tops on a flat base
        PaintBadge(Image, Light, Circle({-3.5f, 1.0f}, 3.0f));
        PaintBadge(Image, Light, Circle({0.5f, -1.0f}, 4.0f));
        PaintBadge(Image, Light, Circle({4.0f, 1.5f}, 2.5f));
        PaintBadge(Image, Light, Box({-3.5f, 1.0f}, {4.0f, 4.0f}));
        break;
    case EBadgePicture::Point:
        // A bulb on a small base
        PaintBadge(Image, Warm, Circle({0.0f, -1.5f}, 4.5f));
        PaintBadge(Image, Light, Box({-2.0f, 3.5f}, {2.0f, 6.0f}));
        break;
    case EBadgePicture::Spot:
        // A lamp head with its beam widening below
        PaintBadge(Image, Light, Box({-2.5f, -6.5f}, {2.5f, -3.0f}));
        PaintBadge(Image, Warm, Convex({{-2.5f, -3.0f}, {2.5f, -3.0f}, {6.0f, 6.0f}, {-6.0f, 6.0f}}));
        break;
    case EBadgePicture::Camera:
    {
        // A body with a lens in front
        const auto Body = Box({-6.0f, -3.5f}, {2.0f, 3.5f});
        PaintBadge(Image, Light, [Body](FVector2 Point)
        { return FMath::Abs(Body(Point)) - 0.75f; });
        PaintBadge(Image, Light, Convex({{2.0f, 0.0f}, {6.5f, -3.0f}, {6.5f, 3.0f}}));
        break;
    }
    case EBadgePicture::Count:
        break;
    }
    return Image;
}

void FViewportBadges::PaintBadge(FImage& Image, FColor Color, const TFunction<float(FVector2)>& Distance)
{
    // The image spans 28 units, the disc and its ring with room to blend their edge; a pixel is covered by how far inside it is
    const float UnitsPerPixel = BadgeUnits / static_cast<float>(FMath::Max(Image.Width, 1));
    for (int32 Y = 0; Y < Image.Height; ++Y)
    {
        for (int32 X = 0; X < Image.Width; ++X)
        {
            const FVector2 Point{(static_cast<float>(X) + 0.5f) * UnitsPerPixel - BadgeUnits * 0.5f, (static_cast<float>(Y) + 0.5f) * UnitsPerPixel - BadgeUnits * 0.5f};
            const float Coverage = FMath::Clamp(0.5f - Distance(Point) / UnitsPerPixel, 0.0f, 1.0f);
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
                const float Mixed = (static_cast<float>(Channels[Channel]) * Alpha + static_cast<float>(Pixel[Channel]) * Below) / FMath::Max(Total, 1.0e-6f);
                Pixel[Channel] = static_cast<uint8>(FMath::Clamp(Mixed + 0.5f, 0.0f, 255.0f));
            }
            Pixel[3] = static_cast<uint8>(FMath::Clamp(Total * 255.0f + 0.5f, 0.0f, 255.0f));
        }
    }
}

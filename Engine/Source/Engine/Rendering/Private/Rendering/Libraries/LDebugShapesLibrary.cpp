#include "Rendering/Libraries/LDebugShapesLibrary.h"

#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Types/FCameraView.h"
#include "UI/Types/UITypes.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"

void LDebugShapesLibrary::Draw(MRenderer& Renderer, const FScenePlane& Plane, const FDebugShape& Shape)
{
    // All of a 2D scene is on one plane, where nothing is in front of a line
    const EDepthTest Depth = Shape.bOnTop || Plane.bFlat ? EDepthTest::OnTop : EDepthTest::Tested;
    switch (Shape.Type)
    {
    case EDebugShape::Line:
    case EDebugShape::Circle:
    case EDebugShape::Box:
    {
        // In a 3D scene they are 3D lines on the plane, over the scene
        if (Renderer.HasScene())
        {
            const TArray<FVector> Points = GetPlaneSegments(Plane, Shape);
            for (int32 Index = 0; Index + 1 < Points.Num(); Index += 2)
            {
                Renderer.DrawLine3D(Points[Index], Points[Index + 1], Shape.Color, Shape.Thickness, EDepthTest::OnTop);
            }
            break;
        }

        // Without one, a line or a circle of the 2D drawing, and a box as four of its lines
        if (Shape.Type == EDebugShape::Line)
        {
            Renderer.DrawWorldLine(Plane.ToPlane(Shape.From), Plane.ToPlane(Shape.To), Shape.Color, Shape.Thickness);
        }
        else if (Shape.Type == EDebugShape::Circle)
        {
            Renderer.DrawWorldCircle(Plane.ToPlane(Shape.From), Shape.Radius, Shape.Color, Shape.Thickness);
        }
        else
        {
            const TArray<FVector> Points = GetPlaneSegments(Plane, Shape);
            for (int32 Index = 0; Index + 1 < Points.Num(); Index += 2)
            {
                Renderer.DrawWorldLine(Plane.ToPlane(Points[Index]), Plane.ToPlane(Points[Index + 1]), Shape.Color, Shape.Thickness);
            }
        }
        break;
    }
    case EDebugShape::Line3D:
        Renderer.DrawLine3D(
            Shape.From, Shape.To, Shape.Color, Shape.Thickness, Depth);
        break;
    case EDebugShape::Arrow3D:
        Renderer.DrawArrow3D(Shape.From, Shape.To, Shape.Color, Shape.Thickness, Shape.Head, Depth);
        break;
    case EDebugShape::Point3D:
        Renderer.DrawPoint3D(
            Shape.From, Shape.Color, Shape.Thickness, Depth);
        break;
    case EDebugShape::Text: break;
    }
}

TArray<FVector> LDebugShapesLibrary::GetPlaneSegments(const FScenePlane& Plane, const FDebugShape& Shape)
{
    static constexpr int32 CircleSegments = 32;
    const FVector2 Center = Plane.ToPlane(Shape.From);
    const float Depth = Plane.GetDepth(Shape.From);
    TArray<FVector2> Corners;
    switch (Shape.Type)
    {
    case EDebugShape::Line: Corners = {Center, Plane.ToPlane(Shape.To)}; break;
    case EDebugShape::Circle:
    {
        const TArray<FVector2> Ring = GetCirclePoints(CircleSegments);
        for (int32 Index = 0; Index + 1 < Ring.Num(); ++Index)
        {
            Corners.Add(Center + Ring[Index] * Shape.Radius);
            Corners.Add(Center + Ring[Index + 1] * Shape.Radius);
        }
        break;
    }
    case EDebugShape::Box:
    {
        // The corners, turned with the box's facing: X along it, Y across
        const FVector2 Along = FVector2::FromAngle(Plane.ToPlaneAngle(Shape.Rotation)) * (Shape.Size.X * 0.5f);
        const FVector2 Across = FVector2(-Along.Y, Along.X).GetSafeNormal() * (Shape.Size.Y * 0.5f);
        const FVector2 Box[] = {
            Center + Along + Across, Center - Along + Across, Center - Along - Across, Center + Along - Across};
        for (int32 Index = 0; Index < 4; ++Index)
        {
            Corners.Add(Box[Index]);
            Corners.Add(Box[(Index + 1) % 4]);
        }
        break;
    }
    case EDebugShape::Line3D:
    case EDebugShape::Arrow3D:
    case EDebugShape::Point3D:
    case EDebugShape::Text:    break;
    }
    TArray<FVector> Points;
    Points.Reserve(Corners.Num());
    for (const FVector2 Corner : Corners)
    {
        Points.Add(Plane.FromPlane(Corner, Depth));
    }
    return Points;
}

void LDebugShapesLibrary::DrawTexts(
    TArrayView<const FDebugShape> Shapes, const TOptional<FCameraView>& View, const WUICanvasWidget& Canvas, FUIFont Font)
{
    if (!View.IsSet())
    {
        return;
    }

    // The same size at any zoom, with a dark copy behind for any background
    static constexpr float FontSize = 13.0f;
    for (const FDebugShape& Shape : Shapes)
    {
        if (Shape.Type != EDebugShape::Text)
        {
            continue;
        }
        const FCameraPoint Point = View->Project(Shape.From, Canvas.GetSize());
        if (Point.Depth <= 0.0f)
        {
            continue;
        }
        const FVector2 Position = Point.Screen - WUICanvasWidget::MeasureText(Font, FontSize, Shape.Text) * 0.5f;
        Canvas.Text(Font, FontSize, Position + FVector2(1.0f, 1.0f), Shape.Text, FColor::Black().WithAlpha(180));
        Canvas.Text(Font, FontSize, Position, Shape.Text, Shape.Color);
    }
}

TArray<FVector2> LDebugShapesLibrary::GetCirclePoints(int32 Segments)
{
    TArray<FVector2> Points;
    Points.Reserve(Segments + 1);
    for (int32 Index = 0; Index <= Segments; ++Index)
    {
        const float Turn = static_cast<float>(Index % Segments) / static_cast<float>(Segments);
        Points.Add(FVector2::FromAngle(2.0f * LMathLibrary::Pi * Turn));
    }
    return Points;
}

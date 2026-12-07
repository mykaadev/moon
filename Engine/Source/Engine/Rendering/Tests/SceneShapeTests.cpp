#include "Debug/DebugTypes.h"
#include "Rendering/Data/FDrawList.h"
#include "Rendering/Library/FDebugShapes.h"
#include "Rendering/MInstanceScene.h"
#include "Rendering/MWorldRenderer.h"
#include "Rendering/Vulkan/Library/FVulkanShapes.h"
#include "Rendering/Vulkan/MVulkanScene.h"
#include "World/FScenePlane.h"

#include <doctest/doctest.h>

TEST_CASE("Scene shapes on top are written after the tested ones, each group in its order")
{
    TArray<FDrawShape> Shapes;
    for (const uint32 OnTop : {1u, 0u, 1u, 0u, 0u})
    {
        Shapes.Add(FDrawShape{.Size = static_cast<float>(Shapes.Num()), .OnTop = OnTop});
    }
    FDrawShape Written[5];
    CHECK(FVulkanShapes::Write(Shapes, Written) == 3);
    const float Order[] = {1.0f, 3.0f, 4.0f, 0.0f, 2.0f};
    for (int32 Index = 0; Index < 5; ++Index)
    {
        CHECK(Written[Index].Size == doctest::Approx(Order[Index]));
        CHECK(Written[Index].OnTop == (Index >= 3 ? 1u : 0u));
    }
}

TEST_CASE("A scene with no meshes has nothing to light, so it skips the light chain")
{
    FDrawScene Scene;
    Scene.Shapes.Add(FDrawShape{});
    CHECK(MVulkanScene::IsEmpty(Scene));
    MInstanceScene Instances(1);
    Scene.Instances = &Instances;
    CHECK(MVulkanScene::IsEmpty(Scene));
    const MInstanceScene::FMeshSection Sections[] = {
        {.Page = 0, .VertexOffset = 0, .FirstIndex = 0, .IndexCount = 3, .State = MInstanceScene::StateTwoSided}};
    Instances.Set(0, nullptr, Sections, MInstanceScene::FPrimitive{});
    CHECK_FALSE(MVulkanScene::IsEmpty(Scene));
}

TEST_CASE("A plane circle becomes 32 3D segments on the plane, at its center's depth")
{
    const FScenePlane Side{.Plane = EScenePlane::Side};
    const FDebugShape Circle{.Kind = EDebugShape::Circle, .From = {40.0f, 100.0f, 200.0f}, .Radius = 50.0f};
    const TArray<FVector> Points = FDebugShapes::GetPlaneSegments(Side, Circle);
    REQUIRE(Points.Num() == 64);
    for (const FVector& Point : Points)
    {
        CHECK(Point.X == doctest::Approx(40.0f));
        CHECK((Side.ToPlane(Point) - FVector2{100.0f, 200.0f}).Length() == doctest::Approx(50.0f));
    }

    // Each segment starts where the last one ended, and the last closes the circle
    for (int32 Index = 2; Index < Points.Num(); Index += 2)
    {
        CHECK((Points[Index] - Points[Index - 1]).Length() == doctest::Approx(0.0f).epsilon(0.001));
    }
    CHECK((Points.Last() - Points[0]).Length() == doctest::Approx(0.0f).epsilon(0.001));
}

TEST_CASE("A plane box gives its four edges and a line its one; 3D shapes give none")
{
    const FScenePlane TopDown;
    const FDebugShape Box{.Kind = EDebugShape::Box, .From = {0.0f, 0.0f, 5.0f}, .Size = {200.0f, 100.0f}};
    CHECK(FDebugShapes::GetPlaneSegments(TopDown, Box).Num() == 8);
    const FDebugShape Line{.Kind = EDebugShape::Line, .From = {0.0f, 0.0f, 5.0f}, .To = {10.0f, 20.0f, 0.0f}};
    const TArray<FVector> Points = FDebugShapes::GetPlaneSegments(TopDown, Line);
    REQUIRE(Points.Num() == 2);
    CHECK(Points[1].X == doctest::Approx(10.0f));
    CHECK(Points[1].Y == doctest::Approx(20.0f));
    CHECK(Points[1].Z == doctest::Approx(5.0f));
    CHECK(FDebugShapes::GetPlaneSegments(TopDown, FDebugShape{.Kind = EDebugShape::Line3D}).IsEmpty());
}

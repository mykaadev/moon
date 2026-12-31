#include "World/Debug/Libraries/LDrawDebugLibrary.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Objects/MWorld.h"

#include <doctest/doctest.h>

#if !ENGINE_BUILD_SHIPPING
TEST_CASE("Debug drawing keeps shapes of a category only while it is on, those without one always, and all until the next step")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    SDebugDrawSubsystem& Debug = World->AddSubsystem<SDebugDrawSubsystem>(ETickGroup::PrePhysics);
    Debug.AddCategory(FDebugCategory("ai.paths", "AI Paths", "Gameplay", FColor::FromHex(0xF2A27E)));
    Debug.AddCategory(FDebugCategory("ai.goals", "AI Goals", "Gameplay", FColor::FromHex(0x7DCB9A)));
    const FVector Up = FVector(0.0f, 0.0f, 100.0f);
    FDebugStyle Paths;
    Paths.Category = "ai.paths";
    LDrawDebugLibrary::Line(*World, FVector::Zero(), Up, Paths);
    CHECK(Debug.GetShapes().IsEmpty());

    Debug.SetShownList("AI.Paths, ai.goals");
    CHECK(Debug.IsShown("ai.paths"));
    CHECK(Debug.GetShownList() == "ai.goals,ai.paths");
    LDrawDebugLibrary::Line(*World, FVector::Zero(), Up, Paths);
    LDrawDebugLibrary::Line(*World, FVector::Zero(), Up, FColor::Red());
    REQUIRE(Debug.GetShapes().Num() == 2);
    CHECK(Debug.GetShapes()[0].Color == FColor::FromHex(0xF2A27E));
    CHECK(Debug.GetShapes()[1].Color == FColor::Red());
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Debug.GetShapes().IsEmpty());
}

TEST_CASE("Debug shapes reach as far as they should, look as their style says, and stay for its seconds")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    SDebugDrawSubsystem& Debug = World->AddSubsystem<SDebugDrawSubsystem>(ETickGroup::PrePhysics);
    const FVector Middle = FVector(100.0f, 200.0f, 300.0f);
    const FVector Up = FVector(0.0f, 0.0f, 50.0f);
    FDebugStyle Style = FDebugStyle(FColor::Red(), 1.0f);
    Style.Thickness = 3.0f;
    Style.bOnTop = true;

    // Each draws one shape around Middle that reaches 50 up and 50 down
    const TFunction<void()> Draws[] = {
        [&] { LDrawDebugLibrary::Line(*World, Middle - Up, Middle + Up, Style); },
        [&] { LDrawDebugLibrary::Arrow(*World, Middle - Up, Middle + Up, Style); },
        [&] { LDrawDebugLibrary::Circle(*World, Middle, FVector::Forward(), 50.0f, Style); },
        [&] { LDrawDebugLibrary::Sphere(*World, Middle, 50.0f, Style); },
        [&] { LDrawDebugLibrary::Box(*World, Middle, FVector(20.0f, 40.0f, 100.0f), FQuat::Identity(), Style); },
        [&] { LDrawDebugLibrary::Capsule(*World, Middle - Up * 0.5f, Middle + Up * 0.5f, 25.0f, Style); },
    };
    for (const TFunction<void()>& Draw : Draws)
    {
        Draw();
        REQUIRE(!Debug.GetShapes().IsEmpty());
        float Lowest = Middle.Z;
        float Highest = Middle.Z;
        for (const FDebugShape& Line : Debug.GetShapes())
        {
            CHECK((Line.Type == EDebugShape::Line3D || Line.Type == EDebugShape::Arrow3D));
            CHECK(Line.Color == FColor::Red());
            CHECK(Line.Thickness == 3.0f);
            CHECK(Line.bOnTop);
            Lowest = LMathLibrary::Min(Lowest, LMathLibrary::Min(Line.From.Z, Line.To.Z));
            Highest = LMathLibrary::Max(Highest, LMathLibrary::Max(Line.From.Z, Line.To.Z));
        }
        CHECK(Lowest == doctest::Approx(Middle.Z - 50.0f));
        CHECK(Highest == doctest::Approx(Middle.Z + 50.0f));
        World->FixedUpdate(0.75f);
        CHECK(!Debug.GetShapes().IsEmpty());
        World->FixedUpdate(0.75f);
        World->FixedUpdate(0.75f);
        CHECK(Debug.GetShapes().IsEmpty());
    }
}

TEST_CASE("A debug trace shows where it hit, which way the surface faces, and the rest of its way faint")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    SDebugDrawSubsystem& Debug = World->AddSubsystem<SDebugDrawSubsystem>(ETickGroup::PrePhysics);
    const FVector From = FVector(0.0f, 0.0f, 100.0f);
    const FVector To = FVector(0.0f, 0.0f, -100.0f);

    // Without a hit it is one line all the way
    LDrawDebugLibrary::Trace(*World, From, To, FDebugTraceHit());
    REQUIRE(Debug.GetShapes().Num() == 1);
    CHECK(Debug.GetShapes()[0].Type == EDebugShape::Line3D);
    CHECK(Debug.GetShapes()[0].From == From);
    CHECK(Debug.GetShapes()[0].To == To);
    World->FixedUpdate(1.0f / 60.0f);

    const FVector Ground = FVector::Zero();
    LDrawDebugLibrary::Trace(*World, From, To, FDebugTraceHit(Ground, FVector::Up()));
    int32 Faint = 0;
    int32 Dots = 0;
    int32 Arrows = 0;
    for (const FDebugShape& Shape : Debug.GetShapes())
    {
        if (Shape.Color.A < 255)
        {
            ++Faint;
            CHECK(Shape.From == Ground);
            CHECK(Shape.To == To);
        }
        if (Shape.Type == EDebugShape::Point3D)
        {
            ++Dots;
            CHECK(Shape.From == Ground);
        }
        if (Shape.Type == EDebugShape::Arrow3D)
        {
            ++Arrows;
            CHECK(Shape.From == Ground);
            CHECK(Shape.To.Z > 0.0f);
        }
    }
    CHECK(Faint == 1);
    CHECK(Dots == 1);
    CHECK(Arrows == 1);
}
#endif

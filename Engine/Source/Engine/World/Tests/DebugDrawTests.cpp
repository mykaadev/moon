#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "World/Debug/Libraries/LDebugLinesLibrary.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Objects/MSession.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Types/FWorldDebugSettings.h"

#include <doctest/doctest.h>

// The categories that these tests make again and again
class LDebugDrawTestLibrary final
{
public: // Functions
    LDebugDrawTestLibrary() = delete;

    /** A view mode named Name, written as Label in menus */
    [[nodiscard]] static FDebugCategory MakeMode(FName Name, FStringView Label)
    {
        FDebugCategory Mode(Name, Label, "View Mode");
        Mode.bMode = true;
        return Mode;
    }

    /** The overlay of AI paths, white */
    [[nodiscard]] static FDebugCategory MakePaths() { return FDebugCategory("ai.paths", "AI Paths", "Gameplay"); }
};

TEST_CASE("Debug drawing keeps shapes only in categories that are on, until the next fixed step")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    SDebugDrawSubsystem& Debug = World->AddSubsystem<SDebugDrawSubsystem>(ETickGroup::PrePhysics);
    Debug.AddCategory(FDebugCategory("ai.paths", "AI Paths", "Gameplay", FColor::FromHex(0xF2A27E)));
    Debug.AddCategory(FDebugCategory("ai.goals", "AI Goals", "Gameplay", FColor::FromHex(0x7DCB9A)));
    Debug.Line("ai.paths", FVector::Zero(), FVector(100.0f, 0.0f, 0.0f));
    CHECK(Debug.GetShapes().IsEmpty());

    Debug.SetShownList("AI.Paths, ai.goals");
    CHECK(Debug.IsShown("ai.paths"));
    CHECK(Debug.GetShownList() == "ai.goals,ai.paths");
    Debug.Line("ai.paths", FVector::Zero(), FVector(100.0f, 0.0f, 0.0f));
    REQUIRE(Debug.GetShapes().Num() == 1);
    CHECK(Debug.GetShapes()[0].Color == FColor::FromHex(0xF2A27E));
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Debug.GetShapes().IsEmpty());
}

TEST_CASE("Debug modes are exclusive, and the shown list leaves them out")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    SDebugDrawSubsystem& Debug = World->AddSubsystem<SDebugDrawSubsystem>(ETickGroup::PrePhysics);
    Debug.AddCategory(LDebugDrawTestLibrary::MakeMode("lit", "Lit"));
    Debug.AddCategory(LDebugDrawTestLibrary::MakeMode("unlit", "Unlit"));
    Debug.AddCategory(LDebugDrawTestLibrary::MakeMode("wireframe", "Wireframe"));
    Debug.AddCategory(FDebugCategory("colliders", "Colliders", "Physics"));
    CHECK(Debug.GetMode() == "lit");

    // Choosing a mode switches the one before off; overlays stay
    Debug.SetShown("colliders", true);
    Debug.SetShown("unlit", true);
    Debug.SetShown("Wireframe", true);
    CHECK(Debug.GetMode() == "wireframe");
    CHECK_FALSE(Debug.IsShown("unlit"));
    CHECK(Debug.IsShown("colliders"));

    // Choosing the same mode again keeps it, and switching it off goes back to lit
    Debug.SetShown("wireframe", true);
    CHECK(Debug.GetMode() == "wireframe");
    Debug.SetShown("wireframe", false);
    CHECK(Debug.GetMode() == "lit");

    // A mode is never saved, and a saved list neither changes the mode nor chooses one
    Debug.SetShown("unlit", true);
    CHECK(Debug.GetShownList() == "colliders");
    Debug.SetShownList("wireframe");
    CHECK(Debug.GetMode() == "unlit");
    CHECK_FALSE(Debug.IsShown("colliders"));
}

TEST_CASE("A shown list set before its categories are added reads back the same")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    SDebugDrawSubsystem& Debug = World->AddSubsystem<SDebugDrawSubsystem>(ETickGroup::PrePhysics);
    Debug.SetShownList("ai.paths,contacts");
    Debug.AddCategory(FDebugCategory("contacts", "Contacts", "Physics"));
    Debug.AddCategory(LDebugDrawTestLibrary::MakePaths());
    CHECK(Debug.IsShown("contacts"));
    CHECK(Debug.GetShownList() == "ai.paths,contacts");
}

TEST_CASE("The session's debug drawing shows what debug.Show names as it starts and after each change")
{
    MSettingRegistry Settings;
    static_cast<void>(Settings.Register<FWorldDebugSettings>());
    REQUIRE(Settings.SetValue("debug.Show", "colliders", ESettingLayer::Project).IsOk());
    MSession Session;
    Session.Seed(Settings);
    SDebugDrawSubsystem& Debug = Session.AddSubsystem<SDebugDrawSubsystem>(ETickGroup::PrePhysics);
    Session.Start();
    CHECK(Debug.GetShownList() == "colliders");

    REQUIRE(Settings.SetValue("debug.Show", "contacts,colliders", ESettingLayer::Console).IsOk());
    CHECK(Debug.GetShownList() == "colliders,contacts");
    Session.Stop();
}

TEST_CASE("Debug shapes and texts with seconds stay for that long in game time")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    SDebugDrawSubsystem& Debug = World->AddSubsystem<SDebugDrawSubsystem>(ETickGroup::PrePhysics);
    Debug.SetShown("ai.goals", true);
    Debug.Text("ai.goals", FVector(10.0f, 20.0f, 0.0f), "chasing", 0.5f);
    Debug.Circle("ai.goals", FVector::Zero(), 50.0f);
    REQUIRE(Debug.GetShapes().Num() == 2);
    CHECK(Debug.GetShapes()[0].Type == EDebugShape::Text);
    CHECK(Debug.GetShapes()[0].Text == "chasing");

    // The circle goes with the next step; the text stays half a second
    World->FixedUpdate(0.25f);
    REQUIRE(Debug.GetShapes().Num() == 1);
    CHECK(Debug.GetShapes()[0].Text == "chasing");
    World->FixedUpdate(0.25f);
    CHECK(Debug.GetShapes().Num() == 1);
    World->FixedUpdate(0.25f);
    CHECK(Debug.GetShapes().IsEmpty());
}

TEST_CASE("A debug shape whose time is not a number goes at the next fixed step")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    SDebugDrawSubsystem& Debug = World->AddSubsystem<SDebugDrawSubsystem>(ETickGroup::PrePhysics);
    Debug.AddCategory(LDebugDrawTestLibrary::MakePaths());
    Debug.SetShown("ai.paths", true);
    Debug.Line("ai.paths", FVector::Zero(), FVector(100.0f, 0.0f, 0.0f), LMathLibrary::Sqrt(-1.0f));
    REQUIRE(Debug.GetShapes().Num() == 1);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Debug.GetShapes().IsEmpty());
}

TEST_CASE("Line builders make a box of twelve different edges, a triangle of three, and a capsule of two balls")
{
    TArray<FDebugShape> Lines;
    LDebugLinesLibrary::AddBox(Lines, FColor::White(), FVector(100.0f, 0.0f, 0.0f), FVector(20.0f, 40.0f, 60.0f), FQuat::Identity());
    REQUIRE(Lines.Num() == 12);
    for (const FDebugShape& Line : Lines)
    {
        CHECK(Line.Type == EDebugShape::Line3D);
        CHECK(LMathLibrary::Abs(Line.From.X - 100.0f) == doctest::Approx(10.0f));
        CHECK(LMathLibrary::Abs(Line.To.Z) == doctest::Approx(30.0f));
    }

    // Each edge joins two corners one side apart, and no two edges join the same corners
    for (int32 Index = 0; Index < Lines.Num(); ++Index)
    {
        const FVector Along = (Lines[Index].To - Lines[Index].From).GetAbs();
        CHECK(((Along.X == 20.0f) + (Along.Y == 40.0f) + (Along.Z == 60.0f)) == 1);
        for (int32 Other = 0; Other < Index; ++Other)
        {
            const bool bSame = (Lines[Other].From == Lines[Index].From && Lines[Other].To == Lines[Index].To)
                || (Lines[Other].From == Lines[Index].To && Lines[Other].To == Lines[Index].From);
            CHECK_FALSE(bSame);
        }
    }

    TArray<FDebugShape> Triangle;
    LDebugLinesLibrary::AddTriangle(Triangle, FColor::White(), FVector::Zero(), FVector(100.0f, 0.0f, 0.0f), FVector(0.0f, 100.0f, 0.0f));
    REQUIRE(Triangle.Num() == 3);
    CHECK(Triangle[2].To == FVector::Zero());

    TArray<FDebugShape> Sphere;
    LDebugLinesLibrary::AddSphere(Sphere, FColor::White(), FVector::Zero(), FQuat::Identity(), 50.0f);
    TArray<FDebugShape> Capsule;
    LDebugLinesLibrary::AddCapsule(Capsule, FColor::White(), FVector::Zero(), FVector(0.0f, 0.0f, 100.0f), FQuat::Identity(), 50.0f);
    CHECK(Capsule.Num() == Sphere.Num() * 2 + 4);
    for (const FDebugShape& Line : Sphere)
    {
        CHECK(Line.From.Length() == doctest::Approx(50.0f).epsilon(0.001));
    }
}

TEST_CASE("The session's debug drawing keeps shapes outside Shipping, and stays empty in Shipping")
{
    MRegistries Registries;
    Registries.AddRegistry<MDebugCategoryRegistry>().Register(LDebugDrawTestLibrary::MakePaths());
    Registries.GetRegistry<MDebugCategoryRegistry>().Register(LDebugDrawTestLibrary::MakeMode("lit", "Lit"));
    MComponentRegistry Types;
    SDebugDrawSubsystem::RegisterSubsystem(Types);
    MSession Session;
    Session.Seed(Registries.GetRegistry<MDebugCategoryRegistry>());
    Session.Start(Types);
    SDebugDrawSubsystem& Debug = Session.GetSubsystem<SDebugDrawSubsystem>();
    Debug.SetShown("ai.paths", true);
    Debug.Line("ai.paths", FVector::Zero(), FVector(1.0f, 0.0f, 0.0f));
#if ENGINE_BUILD_SHIPPING
    CHECK(Debug.GetCategories().IsEmpty());
    CHECK(Debug.GetMode().IsEmpty());
    CHECK(Debug.GetShapes().IsEmpty());
#else
    CHECK(Debug.GetCategories().Num() == 2);
    CHECK(Debug.GetMode() == "lit");
    CHECK(Debug.GetShapes().Num() == 1);
#endif
    Session.Stop();
}

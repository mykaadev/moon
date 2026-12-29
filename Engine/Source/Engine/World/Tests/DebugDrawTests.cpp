#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Objects/MWorld.h"

#include <doctest/doctest.h>

#if !ENGINE_BUILD_SHIPPING
// The categories that these tests make again and again
class LDebugDrawTestLibrary final
{
public: // Functions
    LDebugDrawTestLibrary() = delete;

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
#endif

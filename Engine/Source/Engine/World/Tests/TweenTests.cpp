#include "World/Objects/MWorld.h"
#include "World/Tweens/Subsystems/STweensSubsystem.h"

#include <doctest/doctest.h>

TEST_CASE("A tween moves its value from the start to the end along its easing, after its delay")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    STweensSubsystem& Tweens = World->AddSubsystem<STweensSubsystem>(ETickGroup::Late);
    float Value = -1.0f;
    bool bDone = false;
    const FTweenHandle Handle = Tweens.Create(10.0f, 20.0f, 1.0f).WithDelay(0.5f).OnComplete([&bDone]()
    { bDone = true; }).Bind([&Value](float Now)
    { Value = Now; });
    CHECK(Value == 10.0f);
    Tweens.OnUpdate(*World, 0.5f);
    CHECK(Value == 10.0f);
    Tweens.OnUpdate(*World, 0.5f);
    CHECK(Value == doctest::Approx(15.0f));
    CHECK(Tweens.IsActive(Handle));
    Tweens.OnUpdate(*World, 0.75f);
    CHECK(Value == 20.0f);
    CHECK(bDone);
    CHECK_FALSE(Tweens.IsActive(Handle));
    CHECK(Tweens.GetActiveCount() == 0);
}

TEST_CASE("A binding may start and stop tweens, its own too, while the tweens update")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    STweensSubsystem& Tweens = World->AddSubsystem<STweensSubsystem>(ETickGroup::Late);
    float Started = 0.0f;
    float Other = 0.0f;
    bool bOtherDone = false;
    FTweenHandle Self;
    FTweenHandle OtherHandle;
    int32 Calls = 0;
    const auto Bound = [&Tweens, &Started, &Self, &OtherHandle, &Calls](float)
    {
        // The start shows the first value; the first update starts many tweens and stops one
        if (++Calls == 2)
        {
            for (int32 Index = 0; Index < 64; ++Index)
            {
                Tweens.Create(0.0f, 1.0f, 1.0f).Bind([&Started](float Now)
                { Started = Now; });
            }
            Tweens.Cancel(OtherHandle);
            Tweens.Cancel(Self);
        }
    };
    Self = Tweens.Create(0.0f, 1.0f, 1.0f).Bind(Bound);
    OtherHandle = Tweens.Create(0.0f, 1.0f, 1.0f).OnComplete([&bOtherDone]()
    { bOtherDone = true; })
                      .Bind([&Other](float Now)
    { Other = Now; });
    Tweens.OnUpdate(*World, 0.25f);
    CHECK(Calls == 2);
    CHECK_FALSE(Tweens.IsActive(Self));
    CHECK_FALSE(Tweens.IsActive(OtherHandle));
    CHECK(Other == 0.0f);
    CHECK(Tweens.GetActiveCount() == 64);
    Tweens.OnUpdate(*World, 1.0f);
    CHECK(Started == 1.0f);
    CHECK(Calls == 2);
    CHECK_FALSE(bOtherDone);
    CHECK(Tweens.GetActiveCount() == 0);
}

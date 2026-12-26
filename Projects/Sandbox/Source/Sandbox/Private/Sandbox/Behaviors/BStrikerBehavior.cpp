#include "Sandbox/Behaviors/BStrikerBehavior.h"

#include "Animation/Animators/Components/CAnimatorComponent.h"
#include "Animation/Animators/Libraries/LAnimatorsLibrary.h"
#include "Animation/Animators/Types/FAnimatorEvents.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "World/Objects/MWorld.h"

void BStrikerBehavior::OnSetup()
{
    GetEntity().FindOrAddComponent<FAnimatorEvents>().OnNotify.Add(this, &BStrikerBehavior::OnNotify);
    Input = GetWorld().FindSubsystem<SInputSubsystem>();
    if (Input != nullptr)
    {
        SlashAction = Input->FindAction("Slash");
    }
}

void BStrikerBehavior::OnUpdate(float)
{
    if (SlashAction.IsValid() && Input->WasActionPressed(SlashAction) && LAnimatorsLibrary::GetOver(GetEntity(), "Arms").IsEmpty())
    {
        FPlayOver How;
        How.Slot = "Arms";
        LAnimatorsLibrary::PlayOver(GetEntity(), "Slash", How);
    }
}

void BStrikerBehavior::OnNotify(const FString& Name)
{
    if (Name != "Strike")
    {
        return;
    }
    const FTransform Here = GetEntity().ComputeWorldTransform();
    TArray<FEntity> Near;
    GetWorld().Each<CAnimatorComponent>([this, &Here, &Near](FEntity Other, const CAnimatorComponent&)
    {
        const FVector Seen = Here.InverseTransformPosition(Other.ComputeWorldTransform().Location);
        if (Other != GetEntity() && Seen.X > 0.0f && Seen.Length() < Distance)
        {
            Near.Add(Other);
        }
    });
    FPlayOver How;
    How.Slot = "Hits";
    for (const FEntity Other : Near)
    {
        LAnimatorsLibrary::PlayOver(Other, "Hit", How);
    }
}

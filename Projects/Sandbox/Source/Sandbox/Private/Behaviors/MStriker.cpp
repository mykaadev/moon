#include "Behaviors/MStriker.h"

#include "Animators/Components/AnimatorComponents.h"
#include "Animators/Library/FAnimators.h"
#include "Input/MInput.h"
#include "World/MWorld.h"

void MStriker::OnSetup()
{
    GetEntity().FindOrAddComponent<FAnimatorEvents>().OnNotify.Add(this, &MStriker::OnNotify);
    Input = GetWorld().FindSubsystem<MInput>();
    if (Input != nullptr)
    {
        SlashAction = Input->FindAction("Slash");
    }
}

void MStriker::OnUpdate(float)
{
    if (SlashAction.IsValid() && Input->WasActionPressed(SlashAction) && FAnimators::GetOver(GetEntity(), "Arms").IsEmpty())
    {
        FPlayOver How;
        How.Slot = "Arms";
        FAnimators::PlayOver(GetEntity(), "Slash", How);
    }
}

void MStriker::OnNotify(const FString& Name)
{
    if (Name != "Strike")
    {
        return;
    }
    const FTransform Here = GetEntity().ComputeWorldTransform();
    TArray<MEntity> Near;
    GetWorld().Each<FAnimatorComponent>([this, &Here, &Near](MEntity Other, const FAnimatorComponent&)
    {
        const FVector Seen = Here.InverseTransformPosition(Other.ComputeWorldTransform().Location);
        if (Other != GetEntity() && Seen.X > 0.0f && Seen.Length() < Distance)
        {
            Near.Add(Other);
        }
    });
    FPlayOver How;
    How.Slot = "Hits";
    for (const MEntity Other : Near)
    {
        FAnimators::PlayOver(Other, "Hit", How);
    }
}

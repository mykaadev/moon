#include "Delivery/MDeliveryBay.h"

#include "Components/Data/Components.h"
#include "Delivery/MCargoDelivery.h"
#include "Physics3D/Components/Physics3DComponents.h"

void MDeliveryBay::OnSetup()
{
    Delivery = GetWorld().GetSubsystem<MCargoDelivery>();
    if (Delivery != nullptr)
    {
        Delivery->AddBay(GetEntity());
    }
    GetEntity().FindOrAdd<FBody3DEvents>().OnTouchBegin.Add(this, &MDeliveryBay::OnTouchBegin);
}

void MDeliveryBay::OnTouchBegin(const FTouch3D& Touch)
{
    if (Delivery == nullptr || !Delivery->Deliver(Touch.Other))
    {
        return;
    }
    if (FStaticMeshComponent* const Mesh = Touch.Other.FindToEdit<FStaticMeshComponent>())
    {
        Mesh->Tint = DeliveredTint;
    }
}

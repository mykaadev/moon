#include "Game/MOutpostGame.h"

#include "Debug/MDebugDraw.h"
#include "Delivery/MCargoDelivery.h"
#include "Hud/Data/FOutpostHudState.h"
#include "Hud/UI/SOutpostHud.h"
#include "Physics3D/MPhysics3D.h"
#include "Rover/MRoverAutopilot.h"
#include "Rover/MRoverController.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

void MOutpostGame::OnDrawUI(const SUICanvas& Canvas, const TOptional<FCameraView>& View)
{
    if (!bReady)
    {
        return;
    }
    Hud->Draw(Canvas, MakeHudState(View, Canvas.GetSize()), *PlayerInput);
}

FOutpostHudState MOutpostGame::MakeHudState(const TOptional<FCameraView>& View, FVector2 PictureSize) const
{
    FOutpostHudState State;
    const FVector Location = Rover.ComputeWorldTransform().Location;
    const FVector Base = GameWorld->FromUniverse(FDoubleVector{});
    const FVector ToBase{Base.X - Location.X, Base.Y - Location.Y, 0.0f};
    State.SpeedKilometersPerHour = Controller->GetForwardSpeed() * KilometersPerHourPerCentimeterPerSecond;
    State.BaseDistanceMeters = ToBase.Length() * MetersPerCentimeter;
    State.BaseBearing = GetBearing(Location, Base);
    if (View.IsSet())
    {
        State.Heading = GetBearing(FVector::Zero(), View->Forward);
    }
    AddNearestBay(State, Location, View, PictureSize);
    State.Delivered = Delivery->GetDeliveredCount();
    State.CargoCount = Delivery->GetCargoCount();
    State.ElapsedTime = Delivery->GetElapsedTime();
    State.bComplete = Delivery->IsComplete();
    State.bJustDelivered = Delivery->GetTimeSinceDelivery() < Settings.DeliveryMessageTime;
    State.bShowHints = RunTime < Settings.HintTime;
    State.bPhotoMode = bPhotoMode;
    State.bAutopilot = Autopilot != nullptr;
    return State;
}

void MOutpostGame::AddNearestBay(FOutpostHudState& State, const FVector& Location, const TOptional<FCameraView>& View,
    FVector2 PictureSize) const
{
    float Nearest = 0.0f;
    for (const MEntity Bay : Delivery->GetBays())
    {
        const FVector BayLocation = Bay.ComputeWorldTransform().Location;
        const float Distance = (BayLocation - Location).Length();
        if (State.BayBearing.IsSet() && Distance >= Nearest)
        {
            continue;
        }
        Nearest = Distance;
        State.BayBearing = GetBearing(Location, BayLocation);
        State.BayDistanceMeters = Distance * MetersPerCentimeter;
        const FCameraPoint OnPicture = View.IsSet() ? View->Project(BayLocation, PictureSize) : FCameraPoint{};
        State.BayOnScreen = OnPicture.Depth > 0.0f ? TOptional<FVector2>(OnPicture.Screen) : TOptional<FVector2>();
    }
}

float MOutpostGame::GetBearing(const FVector& From, const FVector& To)
{
    return FMath::RadiansToDegrees(FVector2{To.X - From.X, To.Y - From.Y}.GetAngle());
}

#if !ENGINE_BUILD_SHIPPING
void MOutpostGame::DrawRoute() const
{
    MDebugDraw* const Debug = GameWorld->FindSubsystem<MDebugDraw>();
    if (Autopilot == nullptr || Debug == nullptr || !Debug->IsShown(RouteCategory))
    {
        return;
    }
    const TArrayView<const FVector> Route = Autopilot->GetWaypoints();
    const FVector Lift = FVector::Up() * 50.0f;
    for (int32 Index = 0; Index < Route.Num(); ++Index)
    {
        Debug->Line3D(RouteCategory, Route[Index] + Lift, Route[(Index + 1) % Route.Num()] + Lift);
    }
}

void MOutpostGame::DrawDebugPanel() const
{
    if (!SUI::BeginProperties("Rover"))
    {
        return;
    }
    const FTransform Placed = Rover.ComputeWorldTransform();
    const FRoverControls& Controls = Controller->GetControls();
    SUI::Property("Location");
    const FVector& Location = Placed.Location;
    SUI::TextMono(FString::Format("{:.0f}, {:.0f}, {:.0f} cm", Location.X, Location.Y, Location.Z));
    SUI::Property("Speed");
    SUI::Text(FString::Format("{:.0f} cm/s", Controller->GetForwardSpeed()));
    SUI::Property("Throttle, steer");
    const FStringView Handbrake = Controls.bHandbrake ? ", handbrake" : "";
    SUI::Text(FString::Format("{:.2f}, {:.2f}{}", Controls.Throttle, Controls.Steer, Handbrake));
    SUI::Property("Autopilot");
    FString AutopilotText = "off";
    if (Autopilot != nullptr)
    {
        AutopilotText = FString::Format("waypoint {} of {}, lap {}, {} back-outs", Autopilot->GetNextWaypoint() + 1,
            Autopilot->GetWaypoints().Num(), Autopilot->GetLapCount() + 1,
            Autopilot->GetBackOutCount());
    }
    SUI::Text(AutopilotText);
    SUI::Property("Cargo delivered");
    SUI::Text(FString::Format("{} / {}", Delivery->GetDeliveredCount(), Delivery->GetCargoCount()));
    if (const MPhysics3D* const Physics = GameWorld->FindSubsystem<MPhysics3D>())
    {
        SUI::Property("Bodies");
        SUI::Text(FString::Format("{}", Physics->GetBodyCount()));
    }
    SUI::EndProperties();
}
#endif

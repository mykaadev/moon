#include "Game/MSandboxGame.h"

#include "Components/Data/Components.h"
#include "Console/MConsole.h"
#include "Math/FRotator.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogSandbox{"Sandbox"};

void MSandboxGame::OnStart(MApplication& Application)
{
    // exposure auto, or exposure 15: the camera's exposure, to compare automatic exposure with a fixed one
    Console = &Application.GetConsole();
    Console->RegisterCommand({
        .Name = FString(ExposureCommand),
        .Arguments = "auto | <exposure value>",
        .Description = "Make the camera's exposure automatic, or fix it at an exposure value such as 15 for a sunny day",
        .Run = [this](MConsole& InConsole, TArrayView<const FString> Arguments)
        {
            SetExposure(InConsole, Arguments);
        },
    });

    // A scene with a camera is flown through; otherwise the square shows
    const MEntity SceneCamera = Application.GetWorld().Find("Camera");
    if (SceneCamera.IsValid() && SceneCamera.Has<FCameraComponent>() && SceneCamera.Has<FTransformComponent>())
    {
        Camera = SceneCamera;
        const FRotator Rotation = Camera.Get<FTransformComponent>().Local.Rotation.ToRotator();
        CameraPitch = Rotation.Pitch;
        CameraYaw = Rotation.Yaw;
        FLog::Info(LogSandbox, "WASD flies, Q and E go down and up, the arrow keys look around, Shift goes faster, and Escape quits.");
        return;
    }

    MRenderer& Renderer = Application.GetRenderer();
    Renderer.SetClearColor(BackgroundColor);
    Position = (Renderer.GetOutputSize() - SquareSize) * 0.5f;
    PreviousPosition = Position;

#if !ENGINE_BUILD_SHIPPING
    // The developer overlay starts visible here, so the panel shows at once
    Application.GetUI().GetPanels().Register({
        .Id = "Sandbox.Square",
        .Title = "Sandbox",
        .Group = "Sandbox",
        .Icon = EUIIcon::Entity,
        .DefaultDock = EUIDock::Right,
        .bOpenByDefault = true,
        .Draw = [this]()
        {
            DrawDebugPanel();
        },
    });
    Application.GetUI().SetPanelsVisible(true);
#endif

    FLog::Info(LogSandbox, "Arrow keys or WASD move, Space changes color, F1 shows or hides the developer overlay, and Escape quits.");
}

void MSandboxGame::OnFixedUpdate(MApplication& Application, float FixedDeltaTime)
{
    if (Camera.IsValid())
    {
        return;
    }
    const MInput& Input = Application.GetInput();

    // Screen Y points down, so "up" is negative Y
    FVector2 Direction;
    if (Input.IsKeyDown(EKey::Left) || Input.IsKeyDown(EKey::A))
    {
        Direction.X -= 1.0f;
    }
    if (Input.IsKeyDown(EKey::Right) || Input.IsKeyDown(EKey::D))
    {
        Direction.X += 1.0f;
    }
    if (Input.IsKeyDown(EKey::Up) || Input.IsKeyDown(EKey::W))
    {
        Direction.Y -= 1.0f;
    }
    if (Input.IsKeyDown(EKey::Down) || Input.IsKeyDown(EKey::S))
    {
        Direction.Y += 1.0f;
    }

    PreviousPosition = Position;

    // GetSafeNormal keeps diagonal movement as fast as straight movement
    Position += Direction.GetSafeNormal() * Speed * FixedDeltaTime;

    const FVector2 MaxPosition = Application.GetRenderer().GetOutputSize() - SquareSize;
    Position.X = FMath::Clamp(Position.X, 0.0f, FMath::Max(MaxPosition.X, 0.0f));
    Position.Y = FMath::Clamp(Position.Y, 0.0f, FMath::Max(MaxPosition.Y, 0.0f));
}

void MSandboxGame::OnUpdate(MApplication& Application, float DeltaTime)
{
    const MInput& Input = Application.GetInput();

    if (Input.WasKeyPressed(EKey::Escape))
    {
        Application.RequestExit();
        return;
    }
    if (Camera.IsValid())
    {
        FlyCamera(Input, DeltaTime);
        return;
    }
    if (Input.WasKeyPressed(EKey::Space))
    {
        bUseAlternateColor = !bUseAlternateColor;
    }

    FixedStepAlpha = Application.GetFixedStepAlpha();
}

void MSandboxGame::FlyCamera(const MInput& Input, float DeltaTime)
{
    const auto Axis = [&Input](EKey Negative, EKey Positive)
    {
        return (Input.IsKeyDown(Positive) ? 1.0f : 0.0f) - (Input.IsKeyDown(Negative) ? 1.0f : 0.0f);
    };
    CameraYaw += Axis(EKey::Left, EKey::Right) * TurnSpeed * DeltaTime;
    CameraPitch = FMath::Clamp(CameraPitch + Axis(EKey::Down, EKey::Up) * TurnSpeed * DeltaTime, -89.0f, 89.0f);

    FTransform& Local = Camera.Get<FTransformComponent>().Local;
    Local.Rotation = FRotator{CameraPitch, CameraYaw, 0.0f}.ToQuat();
    const FVector Forward = Local.Rotation.RotateVector(FVector::Forward());
    const FVector Right = Local.Rotation.RotateVector(FVector{0.0f, 1.0f, 0.0f});
    const FVector Move = Forward * Axis(EKey::S, EKey::W) + Right * Axis(EKey::A, EKey::D) + FVector{0.0f, 0.0f, Axis(EKey::Q, EKey::E)};
    const bool bFast = Input.IsKeyDown(EKey::LeftShift) || Input.IsKeyDown(EKey::RightShift);
    Local.Location += Move.GetSafeNormal() * (CameraSpeed * (bFast ? FastCameraFactor : 1.0f) * DeltaTime);
}

void MSandboxGame::SetExposure(MConsole& InConsole, TArrayView<const FString> Arguments)
{
    if (!Camera.IsValid())
    {
        InConsole.Print("exposure needs a scene with a camera.", EConsoleTone::Error);
        return;
    }
    FCameraComponent& Lens = Camera.Get<FCameraComponent>();
    if (Arguments.Num() == 1 && Arguments[0] == "auto")
    {
        Lens.Exposure.bAutomatic = true;
        InConsole.Print("The camera's exposure is automatic.");
        return;
    }
    const TOptional<double> Value = Arguments.Num() == 1 ? Arguments[0].View().ToDouble() : TOptional<double>();
    if (!Value.IsSet())
    {
        InConsole.Print("exposure takes auto, or an exposure value such as 15.", EConsoleTone::Error);
        return;
    }
    Lens.Exposure.bAutomatic = false;
    Lens.Exposure.ExposureValue = static_cast<float>(Value.GetValue());
    InConsole.Print(FString::Format("The camera's exposure is fixed at EV {}.", Lens.Exposure.ExposureValue));
}

void MSandboxGame::OnRender(MRenderer& Renderer)
{
    if (Camera.IsValid())
    {
        return;
    }
    const FVector2 DrawPosition = PreviousPosition + (Position - PreviousPosition) * FixedStepAlpha;
    Renderer.FillRect(DrawPosition, SquareSize, bUseAlternateColor ? AlternateColor : SquareColor);
}

void MSandboxGame::OnShutdown(MApplication& Application)
{
    if (Console != nullptr)
    {
        Console->UnregisterCommand(ExposureCommand);
    }
#if !ENGINE_BUILD_SHIPPING
    if (!Camera.IsValid())
    {
        Application.GetUI().GetPanels().Unregister("Sandbox.Square");
    }
#else
    (void)Application;
#endif
}

#if !ENGINE_BUILD_SHIPPING
void MSandboxGame::DrawDebugPanel()
{
    if (!SUI::BeginProperties("Square"))
    {
        return;
    }
    SUI::Property("Position");
    SUI::TextMono(FString::Format("{:.0f}, {:.0f}", Position.X, Position.Y));
    SUI::Property("Speed");
    SUI::Text(FString::Format("{:.0f} px/s", Speed));
    SUI::Property("Alternate color");
    SUI::Text(bUseAlternateColor ? "On" : "Off");
    SUI::EndProperties();
}
#endif

IMPLEMENT_GAME(MSandboxGame)

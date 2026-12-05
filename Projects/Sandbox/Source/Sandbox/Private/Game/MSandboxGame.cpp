#include "Game/MSandboxGame.h"

#include "Assets/MAssetManager.h"
#include "Assets/MAssetRegistry.h"
#include "Components/Data/Components.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogSandbox{"Sandbox"};

void MSandboxGame::OnStart(MApplication& Application)
{
    AddProjectInput(Application);

    // A scene with a camera is flown through by the camera's Free Camera; otherwise the square shows
    if (const MEntity SceneCamera = Application.GetWorld().FindViewCamera(); SceneCamera.IsValid())
    {
        Camera = SceneCamera;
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

void MSandboxGame::AddProjectInput(MApplication& Application)
{
    // A sandbox takes every .input file it has, rather than naming them one by one
    for (const FAssetEntry& Entry : Application.GetAssets().GetRegistry().GetEntries())
    {
        if (Entry.Type != EAssetType::InputActions)
        {
            continue;
        }
        if (const TResult<void> Added = Application.AddInputActions(Entry.Id); Added.IsError())
        {
            FLog::Error(LogSandbox, "{}", Added.GetError().Message);
        }
    }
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

void MSandboxGame::OnUpdate(MApplication& Application, float /*DeltaTime*/)
{
    const MInput& Input = Application.GetInput();

    if (Input.WasKeyPressed(EKey::Escape))
    {
        Application.RequestExit();
        return;
    }
    if (Camera.IsValid())
    {
        return;
    }
    if (Input.WasKeyPressed(EKey::Space))
    {
        bUseAlternateColor = !bUseAlternateColor;
    }

    FixedStepAlpha = Application.GetFixedStepAlpha();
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

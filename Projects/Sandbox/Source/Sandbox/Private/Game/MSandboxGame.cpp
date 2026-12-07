#include "Game/MSandboxGame.h"

#include "Assets/FAssetId.h"
#include "Components/Data/Components.h"
#include "Input/MInput.h"
#include "Rendering/MRenderer.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogSandbox{"Sandbox"};

void MSandboxGame::OnStart(MApplication& Application)
{
    const TResult<void> Added = Application.AddInputActions(FAssetId::Parse(InputActionsId).GetValue());
    if (Added.IsError())
    {
        FLog::Error(LogSandbox, "{}", Added.GetError().Message);
    }

    // A scene with a camera is flown through by the camera's Free Camera; otherwise the square shows
    bSceneMode = Application.GetWorld().FindViewCamera().IsValid();
    if (bSceneMode)
    {
        PlaceStressMeshes(Application);
        FLog::Info(LogSandbox, "The camera's Free Camera flies it, and Escape quits.");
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

    FLog::Info(LogSandbox,
        "Arrow keys or WASD move, Space changes color, F1 shows or hides the developer overlay, and Escape quits.");
}

void MSandboxGame::OnFixedUpdate(MApplication& Application, float FixedDeltaTime)
{
    if (bSceneMode)
    {
        MoveStressMeshes(FixedDeltaTime);
        return;
    }
    MoveSquare(Application, FixedDeltaTime);
}

void MSandboxGame::MoveSquare(MApplication& Application, float FixedDeltaTime)
{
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
    if (bSceneMode)
    {
        ChurnStressMeshes(Application.GetWorld());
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
    if (bSceneMode)
    {
        return;
    }
    const FVector2 DrawPosition = PreviousPosition + (Position - PreviousPosition) * FixedStepAlpha;
    Renderer.FillRect(DrawPosition, SquareSize, bUseAlternateColor ? AlternateColor : SquareColor);
}

void MSandboxGame::OnShutdown(MApplication& Application)
{
#if !ENGINE_BUILD_SHIPPING
    if (!bSceneMode)
    {
        Application.GetUI().GetPanels().Unregister("Sandbox.Square");
    }
#else
    (void)Application;
#endif
}

void MSandboxGame::PlaceStressMeshes(MApplication& Application)
{
    const MCommandLine& CommandLine = Application.GetCommandLine();
    const int64 Crates = FMath::Clamp<int64>(CommandLine.GetInt("Crates").Get(0), 0, 1000000);
    StressSpheres = FMath::Clamp<int64>(CommandLine.GetInt("Spheres").Get(0), 0, 1000000);
    MovingMeshes = FMath::Clamp<int64>(CommandLine.GetInt("Moving").Get(0), 0, 1000000);
    ChurnedMeshes = FMath::Clamp<int64>(CommandLine.GetInt("Churn").Get(0), 0, 1000000);
    const int64 Total = Crates + StressSpheres;
    MWorld& World = Application.GetWorld();
    for (int64 Index = 0; Index < Total; ++Index)
    {
        StressMeshes.Add(PlaceStressMesh(World, Index, Total, StressSpheres));
    }
    // A crate stretched into a wall between the camera and the field
    if (CommandLine.HasFlag("Wall"))
    {
        MEntity Wall = World.CreateEntity("Wall");
        Wall.Add<FTransformComponent>().Local = {
            .Location = {-400.0f, 0.0f, 0.0f},
            .Rotation = FQuat::Identity(),
            .Scale = {0.2f, 20.0f, 12.0f},
        };
        Wall.Add<FStaticMeshComponent>({.Mesh = FAssetId::Parse(CrateMeshId).GetValue()});
    }
    if (Total > 0)
    {
        FLog::Info(LogSandbox, "Placed {} crates and pillars and {} spheres; {} move, {} churn.", Crates, StressSpheres,
            FMath::Min(MovingMeshes, Total), FMath::Min(ChurnedMeshes, Total));
    }
}

void MSandboxGame::MoveStressMeshes(float FixedDeltaTime)
{
    // Each moving mesh bobs a meter up and down, out of step with its neighbors; they are spread
    // evenly over the field
    MovingSeconds += FixedDeltaTime;
    const int64 Moving = FMath::Min<int64>(MovingMeshes, StressMeshes.Num());
    const int64 Stride = Moving > 0 ? StressMeshes.Num() / Moving : 1;
    for (int64 Index = 0; Index < Moving; ++Index)
    {
        const float Height = 100.0f * FMath::Sin(MovingSeconds * 2.0f + static_cast<float>(Index));
        StressMeshes[Index * Stride].Edit<FTransformComponent>().Local.Location.Z = Height;
    }
}

void MSandboxGame::ChurnStressMeshes(MWorld& World)
{
    // Churned meshes leave and come back as new entities, which take other slots in the renderer
    if (ChurnedMeshes <= 0 || ChurnFrames <= 0 || StressMeshes.IsEmpty())
    {
        return;
    }
    --ChurnFrames;
    for (int64 Churned = 0; Churned < ChurnedMeshes; ++Churned)
    {
        const int64 Index = (ChurnCursor * 7919) % StressMeshes.Num();
        ++ChurnCursor;
        StressMeshes[Index].Destroy();
        StressMeshes[Index] = PlaceStressMesh(World, Index, StressMeshes.Num(), StressSpheres);
    }
}

MEntity MSandboxGame::PlaceStressMesh(MWorld& World, int64 Index, int64 Total, int64 Spheres) const
{
    // A square grid ahead of the camera, the spheres spread evenly through it
    const int64 Side = static_cast<int64>(FMath::Ceil(FMath::Sqrt(static_cast<float>(Total))));
    const float Spacing = StressArea / static_cast<float>(Side);
    const bool bSphere = (Index * Spheres) / Total != ((Index + 1) * Spheres) / Total;
    const FStringView MeshId = bSphere ? SpheresMeshId : (Index % 2 == 0 ? CrateMeshId : PillarMeshId);
    MEntity Placed = World.CreateEntity("Stress");
    const float Row = static_cast<float>(Index / Side);
    const float Column = static_cast<float>(Index % Side) - static_cast<float>(Side) * 0.5f;
    Placed.Add<FTransformComponent>().Local.Location = {Row * Spacing, Column * Spacing, 0.0f};
    Placed.Add<FStaticMeshComponent>({.Mesh = FAssetId::Parse(MeshId).GetValue()});
    return Placed;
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

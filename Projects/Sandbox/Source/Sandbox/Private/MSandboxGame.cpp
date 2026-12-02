#include "Application/MApplication.h"
#include "Application/MGame.h"
#include "CoreMinimal.h"
#include "Input/MInput.h"
#include "Rendering/MRenderer.h"
#include "UI/Widgets/SUI.h"
#include "UI/MUIContext.h"

static constexpr FLogCategory LogSandbox{"Sandbox"};

// The sample game: move a square with the arrow keys or WASD. Space changes its color, F1
// shows the debug panel, Escape quits.
//
// Movement runs in fixed steps; drawing blends the last two steps, so motion stays smooth
// at each frame rate
class MSandboxGame final : public MGame
{
public: // Functions
    //~ Begin MApplicationClient
    void OnStart(MApplication& Application) override
    {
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

    void OnFixedUpdate(MApplication& Application, float FixedDeltaTime) override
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

    void OnUpdate(MApplication& Application, float /*DeltaTime*/) override
    {
        const MInput& Input = Application.GetInput();

        if (Input.WasKeyPressed(EKey::Escape))
        {
            Application.RequestExit();
            return;
        }
        if (Input.WasKeyPressed(EKey::Space))
        {
            bUseAlternateColor = !bUseAlternateColor;
        }

        FixedStepAlpha = Application.GetFixedStepAlpha();
    }

    void OnRender(MRenderer& Renderer) override
    {
        const FVector2 DrawPosition = PreviousPosition + (Position - PreviousPosition) * FixedStepAlpha;
        Renderer.FillRect(DrawPosition, SquareSize, bUseAlternateColor ? AlternateColor : SquareColor);
    }

    void OnShutdown(MApplication& Application) override
    {
#if !ENGINE_BUILD_SHIPPING
        Application.GetUI().GetPanels().Unregister("Sandbox.Square");
#else
        (void)Application;
#endif
    }
    //~ End MApplicationClient

private:
#if !ENGINE_BUILD_SHIPPING
    /** Shows the square state, for development */
    void DrawDebugPanel()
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

private: // Variables
    /** Speed of the square, in pixels per second */
    static constexpr float Speed = 500.0f;

    /** Size of the square, in pixels */
    static constexpr FVector2 SquareSize{48.0f, 48.0f};

    /** Color of the screen behind the square */
    static constexpr FColor BackgroundColor{24, 26, 33};

    /** Color of the square */
    static constexpr FColor SquareColor{90, 170, 250};

    /** Color of the square after Space */
    static constexpr FColor AlternateColor{250, 170, 90};

    /** Top-left corner of the square after the last fixed step, in pixels */
    FVector2 Position;

    /** Top-left corner of the square after the fixed step before the last, in pixels */
    FVector2 PreviousPosition;

    /** Progress toward the next fixed step, from 0 to 1, for drawing between steps */
    float FixedStepAlpha = 0.0f;

    /** True after Space, until Space is pressed again */
    bool bUseAlternateColor = false;
};

IMPLEMENT_GAME(MSandboxGame)

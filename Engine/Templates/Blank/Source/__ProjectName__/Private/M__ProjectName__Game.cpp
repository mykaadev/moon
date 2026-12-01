#include "Application/MApplication.h"
#include "Application/MGame.h"
#include "CoreMinimal.h"
#include "Input/MInput.h"
#include "Rendering/MRenderer.h"

static constexpr FLogCategory Log{{ProjectName}}{"{{ProjectName}}"};

// The game: opens a window and quits on Escape
class M{{ProjectName}}Game final : public MGame
{
public: // Functions
    //~ Begin MApplicationClient
    void OnStart(MApplication& Application) override
    {
        Application.GetRenderer().SetClearColor(BackgroundColor);
        FLog::Info(Log{{ProjectName}}, "Started. Press Escape to quit.");
    }

    void OnUpdate(MApplication& Application, float /*DeltaTime*/) override
    {
        if (Application.GetInput().WasKeyPressed(EKey::Escape))
        {
            Application.RequestExit();
        }
    }
    //~ End MApplicationClient

private: // Variables
    /** Color of the empty screen */
    static constexpr FColor BackgroundColor{30, 34, 42};
};

IMPLEMENT_GAME(M{{ProjectName}}Game)

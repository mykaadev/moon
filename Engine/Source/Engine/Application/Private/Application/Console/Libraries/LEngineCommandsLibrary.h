#pragma once

#include "Core/CoreMinimal.h"

// The commands that every application has
class LEngineCommandsLibrary final
{
public: // Functions
    LEngineCommandsLibrary() = delete;

    /** Adds the commands to Application's; they act on Application, which must outlive them */
    static void Register(class MApplication& Application);

    /** Runs a golden test's and -Exec commands in Console, logging what each printed last */
    static void RunStartCommands(class MConsole& Console, const struct FApplicationDesc& Desc);

private: // Functions
#if !ENGINE_BUILD_SHIPPING
    /** show: switches the debug drawing or view mode Name on or off; without a name, lists them */
    [[nodiscard]] static TResult<struct FCommandResult> Show(class MApplication& Application, FStringView Name);

    /** camera: views the world through the camera Name; without a name, lists the cameras */
    [[nodiscard]] static TResult<struct FCommandResult> Camera(class MApplication& Application, FStringView Name);

    /** away: lets the program go away for Seconds */
    [[nodiscard]] static TResult<struct FCommandResult> Away(class MApplication& Application, FStringView Seconds);

    /** exposure: makes the view camera's exposure automatic, or fixes it at the exposure value in Value */
    [[nodiscard]] static TResult<struct FCommandResult> Exposure(class MApplication& Application, FStringView Value);
#endif

    /** slomo: sets p.TimeScale */
    [[nodiscard]] static TResult<struct FCommandResult> Slomo(class MApplication& Application, FStringView Scale);
};

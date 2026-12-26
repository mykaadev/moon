#pragma once

#include "Core/CoreMinimal.h"

// The console commands every application has
class LEngineCommandsLibrary final
{
public: // Functions
    LEngineCommandsLibrary() = delete;

    /** Adds the commands to Application's console; they act on Application, which must outlive them */
    static void Register(class MApplication& Application);

    /** Runs a golden test's and -Exec commands in Console, logging what each printed last */
    static void RunStartCommands(class MConsole& Console, const struct FApplicationDesc& Desc);

private:
    /** A console command's run function that calls Command with Application */
    [[nodiscard]] static TFunction<void(class MConsole&, TArrayView<const FString>)> Bind(class MApplication& Application, void (*Command)(class MApplication&, class MConsole&, TArrayView<const FString>));

#if !ENGINE_BUILD_SHIPPING
    /** Switches a type of debug drawing or a view mode; with no argument, lists them */
    static void Show(class MApplication& Application, class MConsole& Console, TArrayView<const FString> Arguments);

    /** camera [name]: views the world through the named camera; alone, lists the cameras */
    static void Camera(class MApplication& Application, class MConsole& Console, TArrayView<const FString> Arguments);

    /** exposure auto | <exposure value>: makes the view camera's exposure automatic, or fixes it */
    static void Exposure(class MApplication& Application, class MConsole& Console, TArrayView<const FString> Arguments);
#endif

    /** slomo <scale>: sets p.TimeScale */
    static void Slomo(class MApplication& Application, class MConsole& Console, TArrayView<const FString> Arguments);
};

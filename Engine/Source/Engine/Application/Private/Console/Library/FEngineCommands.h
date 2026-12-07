#pragma once

#include "CoreMinimal.h"

// The console commands that every application has: show, which switches debug drawing and view
// modes, camera, which views the world through a named camera, exposure, and slomo; and the
// commands a run starts with
//
//     FEngineCommands::Register(Application);
//     Application.GetConsole().Execute("show colliders");
class FEngineCommands final
{
public: // Functions
    FEngineCommands() = delete;

    /** Adds the commands to Application's console; they act on Application, which must outlive them */
    static void Register(class MApplication& Application);

    /** Runs a golden-image test's commands, then those of -Exec="stat fps;show colliders", in Console, and logs what each printed last */
    static void RunStartCommands(class MConsole& Console, const struct FApplicationDesc& Desc);

private:
    /** A console command's run function that calls Command with Application */
    [[nodiscard]] static TFunction<void(class MConsole&, TArrayView<const FString>)> Bind(class MApplication& Application, void (*Command)(class MApplication&, class MConsole&, TArrayView<const FString>));

#if !ENGINE_BUILD_SHIPPING
    /** show [category | mode | all | none]: switches a kind of debug drawing or chooses a view mode; alone, lists them */
    static void Show(class MApplication& Application, class MConsole& Console, TArrayView<const FString> Arguments);

    /** camera [name]: views the world through the named camera; alone, lists the cameras */
    static void Camera(class MApplication& Application, class MConsole& Console, TArrayView<const FString> Arguments);

    /** exposure auto | <exposure value>: makes the view camera's exposure automatic, or fixes it */
    static void Exposure(class MApplication& Application, class MConsole& Console, TArrayView<const FString> Arguments);
#endif

    /** slomo <scale>: sets p.TimeScale */
    static void Slomo(class MApplication& Application, class MConsole& Console, TArrayView<const FString> Arguments);
};

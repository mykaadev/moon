#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"

// The page the launcher shows
enum class EBrowserView : uint8
{
    Projects,
    NewProject,
    Templates,
};

// One project in the list, as read from its .project file
struct FProjectEntry final
{
    /** The .project file */
    FString File;

    /** The folder that holds it */
    FString Directory;

    /** The project's name; the file's name while the file cannot be read */
    FString Name;

    /** One line about the project */
    FString Description;

    /** The project's id, as text */
    FString Id;

    /** The project's version */
    FString Version;

    /** The picture that is its icon; empty when it has none */
    FString IconFile;

    /** When it was last opened, in seconds since 1970; 0 when never */
    int64 OpenedAt = 0;

    /** True when the project names a startup scene */
    bool bHasStartupScene = false;

    /** True when the project has C++ of its own, so it is built before it opens */
    bool bHasCode = false;

    /** True when the .project file is still where the list says */
    bool bExists = false;
};

// A project's state as the list shows it: a word and its tone
struct FProjectStatus final
{
    /** The word, such as "Not built" */
    FString Text;

    /** The tone it is shown in */
    EUITone Tone = EUITone::Faint;
};

// A message for the person, shown as a notification
struct FBrowserNotice final
{
    /** How serious it is */
    EUINotify Type = EUINotify::Info;

    /** What it says */
    FString Text;
};

// A line of the toolchain card: what built the launcher, and whether it is as it should be
struct FToolchainLine final
{
    /** What it says, such as "ccache found" */
    FString Text;

    /** True when it is as it should be */
    bool bGood = false;
};

// One line of the build output, with the tone it is shown in
struct FOutputLine final
{
    /** The line's text */
    FString Text;

    /** The tone it is shown in */
    EUITone Tone = EUITone::Muted;
};

// The Output panel's header and its lines
struct FOutputView final
{
    /** What the build is doing */
    FString State = "Idle";

    /** The tone State is shown in */
    EUITone StateTone = EUITone::Faint;

    /** How far it got, from 0 to 1 */
    float Progress = 0.0f;

    /** The tone of the progress bar */
    EUITone BarTone = EUITone::Accent;

    /** True while a build runs, so it can be canceled */
    bool bCanCancel = false;

    /** The log lines; or, without them, one note in its tone */
    TArray<FOutputLine> Lines;
};

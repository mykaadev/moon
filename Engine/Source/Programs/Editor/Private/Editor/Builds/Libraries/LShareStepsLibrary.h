#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/Builds/Types/BuildsTypes.h"

// Follows the steps of Zip Project in the lines that the build tool writes
class LShareStepsLibrary final
{
public: // Functions
    LShareStepsLibrary() = delete;

    /** Every step, waiting, in order */
    [[nodiscard]] static TArray<FShareStep> Make();

    /** Starts the step Name at the run second Now; the one that ran is done */
    static void Begin(TArray<FShareStep>& Steps, FStringView Name, double Now);

    /** Ends the running step in State with Note */
    static void End(TArray<FShareStep>& Steps, EShareState State, FStringView Note, double Now);

    /** Moves Steps along when Line is one that starts or ends a step */
    static void ReadLine(TArray<FShareStep>& Steps, FStringView Line, double Now);

public: // Variables
    /** The first step, which the editor does itself */
    static constexpr FStringView Check = "Check";

private: // Variables
    /** How a line starts that says which step begins, as Shared.cs of the build tool writes it */
    static constexpr FStringView StepPrefix = "Share step: ";

    /** How a line starts that says how the step went */
    static constexpr FStringView ResultPrefix = "Share result: ";
};

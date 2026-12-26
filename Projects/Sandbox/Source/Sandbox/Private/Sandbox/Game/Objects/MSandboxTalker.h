#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Flows/Types/FFlowAnswer.h"
#include "Input/Types/InputTypes.h"

// Shows what a talk of the world says, and gives the talk the answer that the player picks
class MSandboxTalker final
{
public: // Functions
    MSandboxTalker();
    ~MSandboxTalker();

    /** Finds the actions that pick an answer */
    TResult<void> SetUpInput(class MApplication& Application);

    /** Finds the line that a talk is at, and gives it the answer when the player picked one */
    void Update(MApplication& Application);

    /** Draws the line and its answers */
    void Draw(const class WUICanvasWidget& Canvas);

private: // Functions
    /** Finds the step Say where a flow of the world is, and takes over its line and its answers. False when there is none */
    bool FindLine(MApplication& Application);

    /** Loads the screen that the talk Flow asks for, once */
    void LoadScreen(MApplication& Application, FAssetId Flow);

private: // Variables
    /** The input context while a line shows, and its actions */
    static constexpr FStringView Context = "Talk";
    FInputActionId NextAction;
    FInputActionId BackAction;
    FInputActionId PickAction;

    /** The run and the step that wait for an answer; 0 for none */
    int32 Run = 0;
    FString Node;

    /** What shows */
    FString Speaker;
    FString Line;
    TArray<FFlowAnswer> Answers;

    /** The screen, and the asset that it was loaded from */
    TUniquePtr<class MWidgetScreen> Screen;
    FAssetId ScreenId;
};

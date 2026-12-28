#pragma once

#include "Atmosphere/Objects/MAirGrid.h"
#include "Atmosphere/Types/FAirTiles.h"
#include "Core/Jobs/Types/JobsTypes.h"
#include "Rendering/Types/RenderingTypes.h"

// Lets the wind of a world flow around its colliders near an eye. The air takes a step StepTime after the one before, on a worker, and
// what it finds shows from the next step on. So a frame never waits for it, and the same steps always give the same air
class MAirFlow final
{
public: // Functions
    /** Air that takes its steps on Jobs, or at once when that is null */
    explicit MAirFlow(class MJobSystem* InJobs);

    /** Waits for the step that runs */
    ~MAirFlow();

    MAirFlow(const MAirFlow&) = delete;
    MAirFlow& operator=(const MAirFlow&) = delete;

    /** Lets DeltaTime seconds pass in Wind around Eye, between the colliders of Physics */
    void Update(const class SPhysics3DSubsystem& Physics, const FRenderWind& Wind, const FVector& Eye, float DeltaTime);

    /** Gives Wind what solid things change of it now */
    void AddTo(FRenderWind& Wind) const;

private: // Functions
    /** Waits for the step that runs, and shows what the one before it found */
    void Finish();

    /** Keeps the grid around Eye */
    void Follow(const FVector& Eye);

private: // Variables
    /** The time between two steps of the air, in seconds, and the most that one lets pass */
    static constexpr float StepTime = 0.05f;
    static constexpr float LongestStep = 0.2f;

    /** With how many steps, and how long ones, the air begins to go around what is solid, so a scene does not start without */
    static constexpr int32 FirstSteps = 6;
    static constexpr float FirstStepTime = 0.5f;

    /** How far the eye goes from the middle of the grid before that follows, in centimeters */
    static constexpr float Slack = 500.0f;

    /** Shares the work; may be null */
    class MJobSystem* Jobs = nullptr;

    /** The air, which belongs to the step while one runs */
    MAirGrid Grid;

    /** What is known of the colliders around it */
    FAirTiles Tiles;

    /** The step that runs, and what it finds */
    FJobHandle Running;
    TSharedPtr<const FWindGrid> Next;

    /** What the last two steps found */
    TSharedPtr<const FWindGrid> Shown[2];

    /** The wind of the step that runs */
    FRenderWind StepWind;

    /** How long ago the last step began, in seconds */
    float Since = StepTime;
};

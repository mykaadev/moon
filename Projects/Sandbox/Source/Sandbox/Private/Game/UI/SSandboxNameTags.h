#pragma once

#include "CoreMinimal.h"

// Name tags over the copies that the scene's Name Tag Loads choose, as a load for the game's UI:
// each one a name, a number that changes every frame and a bar. Each frame the game gathers the
// tags from its world, then draws the ones its camera sees
//
//     NameTags.Gather(Application.GetWorld());
//     NameTags.Draw(Canvas, View);
class SSandboxNameTags final
{
public: // Functions
    /** Tags drawn in the style and the fonts of UI */
    explicit SSandboxNameTags(const class MUIContext& InUI);

    /** Takes the tags of World's Name Tag Loads, where their copies stand after this frame's fixed steps */
    void Gather(class MWorld& World);

    /** Draws the tags that View sees, nearer than MaxDistance */
    void Draw(const class SUICanvas& Canvas, const struct FCameraView& View) const;

private: // Types
    /** A tag, as gathered */
    struct FTag
    {
        /** Where it hangs, in the world */
        FVector Location;

        /** The number of its copy in its grid */
        int32 Number = 0;

        /** How full its bar is, from 0 to 1 */
        float Fill = 0.0f;
    };

private: // Variables
    /** How far above its copy a tag hangs, in centimeters */
    static constexpr float Height = 140.0f;

    /** How far away a tag still shows, in centimeters */
    static constexpr float MaxDistance = 12000.0f;

    /** A tag's size, in points */
    static constexpr FVector2 TagSize = FVector2(92.0f, 26.0f);

    /** The space inside a tag's edges, in points */
    static constexpr float Padding = 4.0f;

    /** The height of a tag's bar, in points */
    static constexpr float BarHeight = 4.0f;

    /** The tags' font size, in points */
    static constexpr float TextSize = 11.0f;

    /** The UI layer whose style and fonts the tags draw with */
    const class MUIContext& UI;

    /** The tags of the last Gather */
    TArray<FTag> Tags;
};

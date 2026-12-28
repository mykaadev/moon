#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/FDetailSubject.h"
#include "Rendering/Types/FDetailValues.h"

// How much detail one kind of thing needs, such as foliage. Culling, levels of detail and shadows ask these rules, and know no kind
// themselves
struct FDetailRules final
{
    /** The name that finds them, and that the editor shows; unique among every module's */
    FName Name;

    /** What things of the kind get */
    FDetailValues Values;

    /** Whether they are for a placed mesh that names no rules itself. The last registered ones that fit are taken. Asked once when the
     * mesh is placed, and not again for each frame; without it only what names them has them */
    TFunction<bool(const FDetailSubject& Subject)> Fits;

    /** Changes what they give in one view, by what it looks at or what happens in the game. Called once for each view and frame before
     * drawing. A change of what shadows get draws the whole shadow map again, so do not let it change all the time */
    TFunction<void(const struct FSceneView& View, FDetailValues& Values)> Adjust;
};

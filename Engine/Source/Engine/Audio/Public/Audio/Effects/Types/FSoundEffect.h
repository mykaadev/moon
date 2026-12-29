#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/TAnyOf.h"

// Some samples of a sound that is on its way to the speakers, which an effect changes in place
struct FSoundBlock final
{
    /** The samples of each side, as many as Count */
    float* Left = nullptr;
    float* Right = nullptr;
    int32 Count = 0;

    /** How many samples a second has */
    float Rate = 48000.0f;
};

// Something that changes how sounds are heard, such as an echo. To make one, derive a struct from it in a module of the game: its
// values show in the editor, and Process does the work, on the thread of the sound
struct MSTRUCT(Kind, DisplayName("Sound Effect")) FSoundEffect
{
    /** Virtual, so that one of any type can be held */
    virtual ~FSoundEffect() = default;

    /** How many numbers it has to remember from one block to the next. They begin at 0 */
    [[nodiscard]] virtual int32 GetMemorySize([[maybe_unused]] float Rate) const { return 0; }

    /** Changes Block. It must not wait, ask for memory or touch anything of the game: a block takes a few thousandths of a second */
    virtual void Process([[maybe_unused]] const FSoundBlock& Block, [[maybe_unused]] TArrayView<float> Memory) const {}
};

#pragma once

#include "Core/CoreMinimal.h"

// What a character has to be made of for something to work on it
enum class EAnimationArt : uint8
{
    Any,      // pictures or a model
    Pictures, // only flipbooks
    Models,   // only a model with bones
};

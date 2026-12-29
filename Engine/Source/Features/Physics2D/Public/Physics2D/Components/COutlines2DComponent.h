#pragma once

#include "Core/CoreMinimal.h"
#include "Physics2D/Types/FOutline2D.h"

// The outlines of large ground that a system makes in code, such as that of a tile layer. The entity gets a body like that of a Collider 2D.
// Only the pieces that are others than before are made again, so ground can change while a game runs. It is never saved.
// What adds it calls MWorld::NeedSubsystem<SPhysics2DSubsystem>, since a scene may have no other 2D collider
struct COutlines2DComponent final
{
    /** The pieces. Each keeps its place, and null is an empty one */
    TArray<TSharedPtr<const FOutline2D>> Pieces;

    /** How much they grip what slides on them: 0 is ice */
    float Friction = 0.6f;

    /** How much speed a bounce keeps: 0 stops dead, 1 keeps it all */
    float Restitution = 0.0f;
};

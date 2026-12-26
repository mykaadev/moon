#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FQuat.h"
#include "Core/Math/Types/FVector.h"

// How one node moves in a clip. Between two keys it moves evenly; two keys at one time are a jump. What has no keys stays as it is at rest
struct FMeshTrack final
{
    /** The node among the mesh's */
    int32 Node = 0;

    /** When each of Locations is reached, in seconds */
    TArray<float> LocationTimes;

    /** Where it is relative to its parent, in centimeters */
    TArray<FVector> Locations;

    /** When each of Rotations is reached, in seconds */
    TArray<float> RotationTimes;

    /** How it is turned relative to its parent */
    TArray<FQuat> Rotations;

    /** When each of Scales is reached, in seconds */
    TArray<float> ScaleTimes;

    /** Its scale along each axis */
    TArray<FVector> Scales;
};

// A movement of a mesh's nodes, such as a walk
struct FMeshClip final
{
    /** The name it has in the file */
    FString Name;

    /** How long it takes, in seconds; 0 for a single pose */
    float Length = 0.0f;

    /** The nodes that it moves, each once */
    TArray<FMeshTrack> Tracks;
};

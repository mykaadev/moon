#pragma once

#include "Core/CoreMinimal.h"

// A folder that new projects are made from, described by its Template.toml
struct FProjectTemplate final
{
public: // Variables
    /** The name shown to people */
    FString Name;

    /** What a project made from this template contains */
    FString Description;

    /** The picture of a game made from this template, or empty */
    FString PictureFile;

    /** The template folder */
    FString Directory;

    /** The folder of the files that every template gives */
    FString SharedDirectory;

    /** The files a project gets, sorted and relative to Directory or SharedDirectory */
    TArray<FString> Files;
};

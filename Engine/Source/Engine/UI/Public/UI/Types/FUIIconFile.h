#pragma once

#include "Core/CoreMinimal.h"

// A PNG file in the Resources/Icons folder of a module
struct FUIIconFile final
{
    /** The module's name, a point and the file's name without its ending, such as "Garden.Rose" */
    FStringView Name;

    /** Where the file is; empty in Shipping, where the program holds its Bytes */
    FStringView Path;

    /** The file itself, in Shipping */
    TArrayView<const uint8> Bytes;
};

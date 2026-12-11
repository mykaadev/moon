#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

// What an editor module tells the editor about one asset kind it owns
struct FAssetEditorDesc final
{
    /** The asset kind, as its runtime module registered it */
    FName Kind;
};

// What an editor module tells the editor about one component type it owns
struct FComponentEditorDesc final
{
    /** The component's reflected type name; MComponentEditors::Register sets it */
    FName Component;
};

// A named provider of the choices that an Options(...) marker offers, such as a mesh's parts
struct FPropertyOptionsDesc final
{
    /** The name that Options(...) markers use */
    FName Name;
};

#pragma once

#include "CoreMinimal.h"
#include "EditorRegistries/EditorRegistriesTypes.h"
#include "Modules/MRegistry.h"

// The registry of the editor parts of each asset kind, which editor modules register for the kinds their runtime modules own. EditorFramework makes it; editor modules fill it in their Register
class MAssetEditors final : public MRegistry
{
public: // Functions
    /** Adds Desc. Checks that its asset kind is new, naming both modules otherwise */
    void Register(FAssetEditorDesc Desc);

    /** The desc registered under Kind, or null */
    [[nodiscard]] const FAssetEditorDesc* Find(FName Kind) const;

    /** Every registered desc */
    [[nodiscard]] const TArray<FAssetEditorDesc>& GetAll() const { return Descs; }

private: // Variables
    /** The registered descs */
    TArray<FAssetEditorDesc> Descs;

    /** The module that registered each desc, at the same index */
    TArray<FString> Modules;
};

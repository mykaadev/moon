#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Reflection/Objects/MStructObject.h"
#include "World/Subsystems/SSubsystem.h"

// The project's data files, each read once into its struct and kept until the file changes
class SDataLibrarySubsystem final : public SSubsystem
{
public: // Functions
    /** Registers the library with Types as a subsystem of the session, run before each frame draws */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the session's asset registry, which holds the files */
    void Initialize(class MSession& Session) override;

    /** Forgets the files that changed, so they are read again */
    void OnFrame(float DeltaTime) override;

    /** The values of the data file Id, until it changes; null when it cannot be read */
    template <typename DataType>
    [[nodiscard]] const DataType* Find(FAssetId Id)
    {
        return static_cast<const DataType*>(Find(Id, LReflectionLibrary::GetStruct<DataType>()));
    }

    /** The object of Struct that the data file Id holds; null when it cannot be read */
    [[nodiscard]] const void* Find(FAssetId Id, const FStructInfo& Struct);

private: // Variables
    /** Finds the files */
    const class MAssetRegistry* Assets = nullptr;

    /** Read files, by asset; empty for one that cannot be read, so it is not read each frame */
    TMap<FAssetId, MStructObject> Files;
};

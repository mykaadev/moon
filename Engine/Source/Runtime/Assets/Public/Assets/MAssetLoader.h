#pragma once

#include "Assets/AssetsTypes.h"
#include "CoreMinimal.h"
#include "Images/Data/FGrayImage.h"
#include "Jobs/JobsTypes.h"
#include "Meshes/Data/FMeshData.h"

// Reads the CPU data of meshes and height maps once each, on worker threads, and shares it
// between everything that uses it: drawing, physics and tools. Data stays in the loader until
// ReleaseUnused finds that nothing else holds it. Main thread only
//
//     MAssetLoader& Loader = Application.GetAssets().GetLoader();
//     TResult<TSharedPtr<const FMeshData>> Rover = Loader.LoadMeshData(RoverId);
//     const FTransform Wheel = FMeshes::GetNodeTransform(**Rover, FMeshes::FindNode(**Rover, "Wheel_FL"));
class MAssetLoader final
{
public: // Functions
    /** A loader of the assets InRegistry knows. With InJobs, reads run on its workers; without, on the calling thread */
    MAssetLoader(const class MAssetRegistry& InRegistry, class MJobSystem* InJobs);

    /** Waits for the reads that are still running */
    ~MAssetLoader();

    MAssetLoader(const MAssetLoader&) = delete;
    MAssetLoader& operator=(const MAssetLoader&) = delete;

    /** Starts reading the mesh Id on a worker, unless it is read, being read or failed. FindMeshData has it once it is done */
    void RequestMeshData(FAssetId Id);

    /** The mesh Id when it is read, else null */
    [[nodiscard]] TSharedPtr<const FMeshData> FindMeshData(FAssetId Id) const;

    /** The mesh Id: at once when it is read, after waiting for its read when one is running, or read now. Fails, each time, when it cannot be read */
    [[nodiscard]] TResult<TSharedPtr<const FMeshData>> LoadMeshData(FAssetId Id);

    /** Makes Data, made in code, the mesh Id, with its box and tree of boxes made */
    void AddMeshData(FAssetId Id, FMeshData Data);

    /** The heights of the image Id, read now the first time. Fails, each time, when it cannot be read */
    [[nodiscard]] TResult<TSharedPtr<const FGrayImage>> LoadHeightMap(FAssetId Id);

    /** Makes Image, made in code, the height map Id */
    void AddHeightMap(FAssetId Id, FGrayImage Image);

    /** What reading the mesh Id left out or could not do well, as sentences; empty while it is not read */
    [[nodiscard]] TArrayView<const FString> GetWarnings(FAssetId Id) const;

    /** A number that changes each time new data for the asset Id arrives, and is never used twice, so a holder knows to make again what it made from it; 0 while it holds none */
    [[nodiscard]] uint32 GetGeneration(FAssetId Id) const;

    /** Reads the mesh or height map Id again, also after it failed, as when its file changed; holders keep the old data, and the new data comes with a new generation */
    void Reload(FAssetId Id);

    /** Forgets the data that nothing else holds, so its memory is freed; failed assets stay failed */
    void ReleaseUnused();

    /** Takes the reads that workers finished and logs their warnings and failures, once each. Call it once per frame */
    void Update();

    /** True while a worker reads a mesh */
    [[nodiscard]] bool IsLoading() const;

    /** True while a worker reads the mesh Id */
    [[nodiscard]] bool IsLoading(FAssetId Id) const;

private:
    /** A mesh that was asked for: its data, or why it failed, and a read that may be running */
    struct FMeshEntry final
    {
        /** The data, once read */
        TSharedPtr<const FMeshData> Data;

        /** What the read left out or could not do well */
        TArray<FString> Warnings;

        /** Why it cannot be read, a full sentence; empty when it can */
        FString Error;

        /** Changes each time new data or a new error arrives */
        uint32 Generation = 0;

        /** The running read, or an empty handle */
        FJobHandle Job;

        /** What the running read hands back, written by its job; null when none runs */
        TSharedPtr<struct FMeshRead> Read;
    };

    /** A height map that was asked for */
    struct FHeightMapEntry final
    {
        /** The heights, once read */
        TSharedPtr<const FGrayImage> Image;

        /** Why it cannot be read, a full sentence; empty when it can */
        FString Error;

        /** Changes each time it is read again */
        uint32 Generation = 0;
    };

    /** Starts the read of the mesh Id into Entry on a worker; reads it now when there are no workers or its file is unknown */
    void StartRead(FAssetId Id, FMeshEntry& Entry);

    /** Takes the finished read of Entry, the mesh Id, and logs what it found */
    void FinishRead(FAssetId Id, FMeshEntry& Entry);

    /** The file of the asset Id, after checking that it is of the type Expected */
    [[nodiscard]] TResult<FString> FindPath(FAssetId Id, EAssetType Expected) const;

private: // Variables
    /** Finds the files of assets; the loader's creator owns it */
    const class MAssetRegistry& Registry;

    /** Runs the reads, or null to read on the calling thread; the application owns it */
    class MJobSystem* Jobs = nullptr;

    /** The meshes asked for, by asset */
    TMap<FAssetId, FMeshEntry> Meshes;

    /** The height maps asked for, by asset */
    TMap<FAssetId, FHeightMapEntry> HeightMaps;

    /** The last generation given to any asset */
    uint32 LastGeneration = 0;
};

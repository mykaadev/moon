#pragma once

#include "Core/CoreMinimal.h"

// The shader that a material graph wrote, shared by all materials that need the same one
class MMaterialShader final
{
public: // Functions
    /** A shader that is still to be made, for InStore */
    explicit MMaterialShader(class MVulkanAssetStore& InStore);

    /** Gives it back once no frame draws with it */
    ~MMaterialShader();

    MMaterialShader(const MMaterialShader&) = delete;
    MMaterialShader& operator=(const MMaterialShader&) = delete;

    /** True once materials can draw with it */
    [[nodiscard]] bool IsReady() const { return Number != 0; }

    /** The number that materials name it by, once it is ready */
    [[nodiscard]] uint32 GetNumber() const { return Number; }

    /** Why it cannot be made; empty while nothing is wrong */
    [[nodiscard]] const FString& GetError() const { return Error; }

private:
    // It makes the shaders
    friend class MMaterialShaders;

private: // Variables
    /** The store that has the pipelines */
    class MVulkanAssetStore& Store;

    /** Its number there; 0 until it is ready */
    uint32 Number = 0;

    /** Why it cannot be made */
    FString Error;
};

#pragma once

#include "Core/Strings/Types/FStringView.h"

// Facts about the build this code was compiled in
class LBuildLibrary final
{
public: // Functions
    LBuildLibrary() = delete;

    /** The build configuration's name: Debug, Development or Shipping */
    [[nodiscard]] static constexpr FStringView GetConfigurationName()
    {
#if ENGINE_BUILD_DEBUG
        return "Debug";
#elif ENGINE_BUILD_DEVELOPMENT
        return "Development";
#else
        return "Shipping";
#endif
    }

    /** The engine's website, with its documentation */
    static constexpr FStringView DocumentationUrl = "https://mykaadev.github.io/moon/";
};

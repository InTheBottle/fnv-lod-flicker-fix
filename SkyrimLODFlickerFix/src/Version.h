#pragma once

#include <SKSE/SKSE.h>

using namespace std::literals;

namespace Version
{
    inline constexpr auto NAME = "SkyrimLODFlickerFix"sv;
    inline constexpr auto AUTHOR = ""sv;
    inline constexpr auto EMAIL = ""sv;
    
    inline constexpr REL::Version VERSION = { 1, 0, 0, 0 };
}

// SKSE plugin info - this is used by CommonLibSSE-NG's SKSEPluginLoad macro
SKSEPluginInfo(
    .Version = Version::VERSION,
    .Name = "Skyrim LOD Flicker Fix",
    .Author = "",
    .SupportEmail = "",
    .StructCompatibility = SKSE::StructCompatibility::Independent,
    .RuntimeCompatibility = SKSE::VersionIndependence::AddressLibrary
)

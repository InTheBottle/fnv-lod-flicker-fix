# Skyrim LOD Flicker Fix

A SKSE plugin that implements a reversed depth buffer (Reverse-Z) to fix LOD flickering and Z-fighting issues in Skyrim SE/AE/VR.

## Description

This plugin ports the LOD Flicker Fix technique from Fallout: New Vegas to Skyrim. It works by reversing the depth buffer direction, which provides better precision for distant objects and eliminates Z-fighting artifacts commonly seen on distant terrain and LOD meshes.

### Technical Details

The fix implements several modifications:
1. **Swaps depth comparison functions** - Maps `D3D11_COMPARISON_LESS` to `D3D11_COMPARISON_GREATER` (and vice versa)
2. **Reverses depth clear value** - Clears to 0.0 instead of 1.0
3. **Modifies projection matrix** - Adjusts the projection matrix for reversed depth range

## Requirements

- Skyrim Special Edition, Anniversary Edition, or VR
- [SKSE64](https://skse.silverlock.org/) (or SKSEVR for VR)
- [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444) (or VR version)
- **Shader modifications required** - Shaders must be modified to work with reversed depth

## Installation

1. Install SKSE64/SKSEVR
2. Install Address Library
3. Copy `SkyrimLODFlickerFix.dll` to `Data/SKSE/Plugins/`

## Building from Source

### Prerequisites

- Visual Studio 2022 or later
- CMake 3.24+
- vcpkg
- Ninja (optional, but recommended)

### Build Steps

```powershell
# Clone the repository
git clone https://github.com/your-repo/SkyrimLODFlickerFix.git
cd SkyrimLODFlickerFix

# Configure with CMake (Release)
cmake --preset release

# Build
cmake --build build/release
```

### Environment Variables (Optional)

- `VCPKG_ROOT` - Path to vcpkg installation
- `SKYRIM_FOLDER` - Path to Skyrim installation (for auto-deployment)
- `SKYRIM_MODS_FOLDER` - Path to mod staging folder (e.g., for Mod Organizer 2)

## Compatibility

- **ENB**: May conflict with ENB's depth buffer modifications. Testing required.
- **ReShade**: Should be compatible, but may require ReShade depth buffer settings adjustment.
- **Other SKSE plugins**: Generally compatible.

## Implementation Status

### Implemented
- ✅ ClearDepthStencilView hook - Changes depth clear from 1.0 to 0.0
- ✅ OMSetDepthStencilState hook - Swaps LESS/GREATER depth comparisons
- ✅ D3D11 context vtable hooking via BSRenderManager

### TODO
- ⬜ Projection matrix modification for true reverse-Z
- ⬜ Shader modifications (similar to "Fallout Shader Loader" requirement in FNV)
- ⬜ Handle shadow mapping depth buffers separately
- ⬜ VR-specific testing and fixes

## Known Issues

- Shader modifications are required for full functionality - shaders that read/compare depth values need to be updated
- Without shader modifications, some visual artifacts may occur
- May need additional fixes for post-processing effects that use depth

## Credits

- Original FNV implementation
- [CommonLibSSE-NG](https://github.com/CharmedBaryon/CommonLibSSE-NG) for cross-version CommonLib support
- [Nukem9/skyrimse-test](https://github.com/Nukem9/skyrimse-test) for reverse-engineered BSGraphics structures
- [Community Shaders](https://github.com/doodlum/skyrim-community-shaders) for Address Library IDs reference
- SKSE Team

## License

MIT License

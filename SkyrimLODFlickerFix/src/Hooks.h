#pragma once

namespace Hooks
{
    // LOD Flicker Fix - Reverse-Z Implementation
    // 
    // This implements reverse-Z depth buffering for Skyrim:
    // - Patches ClearDepthStencilView to clear to 0.0 instead of 1.0
    // - Swaps depth comparison functions (LESS <-> GREATER)
    //
    // This dramatically improves depth precision for distant objects,
    // eliminating Z-fighting/flickering on distant LOD meshes.
    
    void Install();
}

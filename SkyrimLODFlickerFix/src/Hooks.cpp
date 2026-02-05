#include "Hooks.h"
#include <d3d11.h>
#include <DirectXMath.h>
#include <mutex>
#include <unordered_map>

namespace Hooks
{
    // =========================================================================
    // Address Library IDs
    // =========================================================================
    
    // UpdateGPUCameraData_Finalise - where we modify projection matrix
    // SE: 75711, AE: 75711 (same ID, different address)
    constexpr REL::RelocationID UpdateGPUCameraData_ID(75711, 75711);
    
    // =========================================================================
    // Structures matching game layout
    // =========================================================================
    
    // Vector4 for matrix operations
    struct Vector4
    {
        float x, y, z, w;
    };
    
    // Matrix matching game's row-major 4x4
    struct Matrix
    {
        float m[4][4];
        
        Matrix Transpose() const
        {
            Matrix result;
            for (int i = 0; i < 4; i++) {
                for (int j = 0; j < 4; j++) {
                    result.m[i][j] = m[j][i];
                }
            }
            return result;
        }
    };
    
    // ViewData structure matching BSGraphics::State camera data
    struct alignas(16) ViewData
    {
        Vector4 viewUp;                            // 00
        Vector4 viewRight;                         // 10
        Vector4 viewForward;                       // 20
        Matrix viewMat;                            // 30
        Matrix projMat;                            // 70
        Matrix viewProjMat;                        // B0
        Matrix unknownMat1;                        // F0
        Matrix viewProjMatrixUnjittered;           // 130
        Matrix previousViewProjMatrixUnjittered;   // 170
        Matrix projMatrixUnjittered;               // 1B0
        Matrix unknownMat2;                        // 1F0
        float viewPort[4];                         // 230
        RE::NiPoint2 viewDepthRange;               // 240
        char _pad0[0x8];                           // 248
    };
    static_assert(sizeof(ViewData) == 0x250);
    static_assert(offsetof(ViewData, projMat) == 0x70);
    static_assert(offsetof(ViewData, viewDepthRange) == 0x240);
    
    // =========================================================================
    // Global state
    // =========================================================================
    
    static ID3D11Device* g_Device = nullptr;
    static ID3D11DeviceContext* g_Context = nullptr;
    static bool g_ReverseZEnabled = true;
    static bool g_ModifyProjectionMatrix = true;
    static bool g_DebugLogOnce = true;
    static bool g_VtableHooked = false;
    
    // D3D11 vtable hook storage
    typedef void (STDMETHODCALLTYPE *ClearDepthStencilView_t)(
        ID3D11DeviceContext* This,
        ID3D11DepthStencilView* pDepthStencilView,
        UINT ClearFlags,
        FLOAT Depth,
        UINT8 Stencil);
    static ClearDepthStencilView_t g_OriginalClearDepthStencilView = nullptr;
    
    typedef void (STDMETHODCALLTYPE *OMSetDepthStencilState_t)(
        ID3D11DeviceContext* This,
        ID3D11DepthStencilState* pDepthStencilState,
        UINT StencilRef);
    static OMSetDepthStencilState_t g_OriginalOMSetDepthStencilState = nullptr;
    
    // ID3D11DeviceContext vtable indices
    // From d3d11.h interface definition
    constexpr int ClearDepthStencilView_VTableIndex = 53;
    constexpr int OMSetDepthStencilState_VTableIndex = 36;
    
    // Cache for swapped depth stencil states (original -> reversed)
    static std::unordered_map<ID3D11DepthStencilState*, ID3D11DepthStencilState*> g_DepthStateCache;
    static std::mutex g_DepthStateCacheMutex;
    
    // =========================================================================
    // ClearDepthStencilView hook - changes 1.0 to 0.0 for reverse-Z
    // =========================================================================
    
    void STDMETHODCALLTYPE hk_ClearDepthStencilView(
        ID3D11DeviceContext* This,
        ID3D11DepthStencilView* pDepthStencilView,
        UINT ClearFlags,
        FLOAT Depth,
        UINT8 Stencil)
    {
        // For reverse-Z: clear to 0.0 instead of 1.0
        FLOAT reverseDepth = (Depth == 1.0f) ? 0.0f : Depth;
        
        static bool logOnce = true;
        if (logOnce) {
            SKSE::log::info("ClearDepthStencilView hook called! Depth {} -> {}", Depth, reverseDepth);
            logOnce = false;
        }
        
        if (g_OriginalClearDepthStencilView) {
            g_OriginalClearDepthStencilView(This, pDepthStencilView, ClearFlags, reverseDepth, Stencil);
        }
    }
    
    // =========================================================================
    // Helper: Reverse depth comparison function
    // =========================================================================
    
    static D3D11_COMPARISON_FUNC ReverseDepthFunc(D3D11_COMPARISON_FUNC func)
    {
        switch (func) {
            case D3D11_COMPARISON_LESS:          return D3D11_COMPARISON_GREATER;
            case D3D11_COMPARISON_LESS_EQUAL:    return D3D11_COMPARISON_GREATER_EQUAL;
            case D3D11_COMPARISON_GREATER:       return D3D11_COMPARISON_LESS;
            case D3D11_COMPARISON_GREATER_EQUAL: return D3D11_COMPARISON_LESS_EQUAL;
            default:                             return func; // NEVER, ALWAYS, EQUAL, NOT_EQUAL unchanged
        }
    }
    
    // =========================================================================
    // OMSetDepthStencilState hook - swap depth comparison functions
    // =========================================================================
    
    void STDMETHODCALLTYPE hk_OMSetDepthStencilState(
        ID3D11DeviceContext* This,
        ID3D11DepthStencilState* pDepthStencilState,
        UINT StencilRef)
    {
        if (!pDepthStencilState || !g_Device) {
            if (g_OriginalOMSetDepthStencilState) {
                g_OriginalOMSetDepthStencilState(This, pDepthStencilState, StencilRef);
            }
            return;
        }
        
        ID3D11DepthStencilState* reversedState = nullptr;
        
        // Check cache first
        {
            std::lock_guard<std::mutex> lock(g_DepthStateCacheMutex);
            auto it = g_DepthStateCache.find(pDepthStencilState);
            if (it != g_DepthStateCache.end()) {
                reversedState = it->second;
            }
        }
        
        // Create reversed state if not cached
        if (!reversedState) {
            D3D11_DEPTH_STENCIL_DESC desc;
            pDepthStencilState->GetDesc(&desc);
            
            // Reverse the depth comparison function
            D3D11_COMPARISON_FUNC originalFunc = desc.DepthFunc;
            desc.DepthFunc = ReverseDepthFunc(desc.DepthFunc);
            
            static bool logOnce = true;
            if (logOnce && originalFunc != desc.DepthFunc) {
                SKSE::log::info("OMSetDepthStencilState: Reversed {} -> {}", 
                    (int)originalFunc, (int)desc.DepthFunc);
                logOnce = false;
            }
            
            HRESULT hr = g_Device->CreateDepthStencilState(&desc, &reversedState);
            if (SUCCEEDED(hr) && reversedState) {
                std::lock_guard<std::mutex> lock(g_DepthStateCacheMutex);
                g_DepthStateCache[pDepthStencilState] = reversedState;
            } else {
                // Fallback to original if creation failed
                reversedState = pDepthStencilState;
            }
        }
        
        if (g_OriginalOMSetDepthStencilState) {
            g_OriginalOMSetDepthStencilState(This, reversedState, StencilRef);
        }
    }
    
    // =========================================================================
    // Install D3D11 vtable hooks
    // =========================================================================
    
    static void InstallD3D11Hooks()
    {
        if (g_VtableHooked || !g_Context) {
            return;
        }
        
        SKSE::log::info("Installing D3D11 DeviceContext vtable hooks...");
        
        // Get the vtable pointer
        void** vtable = *reinterpret_cast<void***>(g_Context);
        
        // Store original functions
        g_OriginalClearDepthStencilView = reinterpret_cast<ClearDepthStencilView_t>(
            vtable[ClearDepthStencilView_VTableIndex]);
        g_OriginalOMSetDepthStencilState = reinterpret_cast<OMSetDepthStencilState_t>(
            vtable[OMSetDepthStencilState_VTableIndex]);
        
        SKSE::log::info("  Original ClearDepthStencilView: {:p}", (void*)g_OriginalClearDepthStencilView);
        SKSE::log::info("  Original OMSetDepthStencilState: {:p}", (void*)g_OriginalOMSetDepthStencilState);
        
        // Make vtable writable for both entries
        DWORD oldProtect;
        if (!VirtualProtect(&vtable[OMSetDepthStencilState_VTableIndex], 
            (ClearDepthStencilView_VTableIndex - OMSetDepthStencilState_VTableIndex + 1) * sizeof(void*), 
            PAGE_EXECUTE_READWRITE, &oldProtect)) {
            SKSE::log::error("Failed to change vtable protection!");
            return;
        }
        
        // Replace vtable entries
        vtable[ClearDepthStencilView_VTableIndex] = reinterpret_cast<void*>(hk_ClearDepthStencilView);
        vtable[OMSetDepthStencilState_VTableIndex] = reinterpret_cast<void*>(hk_OMSetDepthStencilState);
        
        // Restore protection
        VirtualProtect(&vtable[OMSetDepthStencilState_VTableIndex], 
            (ClearDepthStencilView_VTableIndex - OMSetDepthStencilState_VTableIndex + 1) * sizeof(void*), 
            oldProtect, &oldProtect);
        
        g_VtableHooked = true;
        
        SKSE::log::info("  ClearDepthStencilView hooked (depth clear 1.0 -> 0.0)");
        SKSE::log::info("  OMSetDepthStencilState hooked (LESS -> GREATER, etc.)");
    }
    
    // =========================================================================
    // Projection matrix modification for reverse Z
    // =========================================================================
    
    static void ApplyReverseZToMatrix(Matrix& projMatrix, float cameraNear, float cameraFar)
    {
        // Based on fnv-lod-flicker-fix implementation
        // For reverse Z: near maps to 1, far maps to 0
        //
        // Standard projection (OpenGL-style to [0,1]):
        //   _33 = far / (far - near)
        //   _43 = -(near * far) / (far - near)
        //
        // Reverse-Z:
        //   _33 = -near / (far - near) = near / (near - far)
        //   _43 = (near * far) / (far - near)
        
        if (cameraFar <= cameraNear || cameraNear <= 0.0f) {
            SKSE::log::warn("Invalid camera frustum: near={}, far={}", cameraNear, cameraFar);
            return;
        }
        
        float fInvFmN = 1.0f / (cameraFar - cameraNear);
        
        // Apply reverse Z transformation
        projMatrix.m[2][2] = -(cameraNear * fInvFmN);
        projMatrix.m[3][2] = cameraNear * cameraFar * fInvFmN;
    }
    
    // Matrix multiply helper
    static Matrix MatrixMultiply(const Matrix& a, const Matrix& b)
    {
        Matrix result = {};
        for (int i = 0; i < 4; i++) {
            for (int j = 0; j < 4; j++) {
                for (int k = 0; k < 4; k++) {
                    result.m[i][j] += a.m[i][k] * b.m[k][j];
                }
            }
        }
        return result;
    }
    
    // =========================================================================
    // Hook: UpdateGPUCameraData_Finalise
    // =========================================================================
    
    struct UpdateGPUCameraData_Hook
    {
        static void thunk(RE::BSGraphics::State* a1, ViewData* a2, RE::NiCamera* a3, char a4)
        {
            // Call original first
            func(a1, a2, a3, a4);
            
            if (!g_ReverseZEnabled || !a2) {
                return;
            }
            
            // One-time D3D11 vtable hook installation
            static std::once_flag vtableHookOnce;
            std::call_once(vtableHookOnce, []() {
                // Get context from renderer
                auto* renderer = RE::BSRenderManager::GetSingleton();
                if (renderer) {
                    auto& runtimeData = renderer->GetRuntimeData();
                    g_Device = runtimeData.forwarder;
                    g_Context = runtimeData.context;
                    SKSE::log::info("Got D3D11 Device: {:p}, Context: {:p}", 
                        (void*)g_Device, (void*)g_Context);
                    InstallD3D11Hooks();
                }
            });
            
            // Get camera near/far from the NiCamera frustum
            float cameraNear = 10.0f;   // Default fallback
            float cameraFar = 50000.0f; // Default fallback
            
            if (a3) {
                // NiCamera has viewFrustum with near/far
                cameraNear = a3->GetRuntimeData2().viewFrustum.fNear;
                cameraFar = a3->GetRuntimeData2().viewFrustum.fFar;
            }
            
            // Debug logging (once)
            if (g_DebugLogOnce) {
                SKSE::log::info("=== ReverseZ Debug Info ===");
                SKSE::log::info("UpdateGPUCameraData hook called!");
                SKSE::log::info("Camera frustum: near={}, far={}", cameraNear, cameraFar);
                SKSE::log::info("projMat row 2: [{}, {}, {}, {}]", 
                    a2->projMat.m[2][0], a2->projMat.m[2][1], a2->projMat.m[2][2], a2->projMat.m[2][3]);
                SKSE::log::info("projMat row 3: [{}, {}, {}, {}]", 
                    a2->projMat.m[3][0], a2->projMat.m[3][1], a2->projMat.m[3][2], a2->projMat.m[3][3]);
                SKSE::log::info("viewDepthRange: x={}, y={}", 
                    a2->viewDepthRange.x, a2->viewDepthRange.y);
                g_DebugLogOnce = false;
            }
            
            if (g_ModifyProjectionMatrix && cameraNear > 0.0f && cameraFar > cameraNear) {
                float fInvFmN = 1.0f / (cameraFar - cameraNear);
                
                // Reverse-Z projection: _33 = -n/(f-n), _43 = fn/(f-n)
                float new_33 = -(cameraNear * fInvFmN);
                float new_43 = cameraNear * cameraFar * fInvFmN;
                
                // Apply to projection matrices only
                // Community Shaders uses _33 and _43 notation, we'll try both layouts
                // Row-major: m[2][2] = _33, m[3][2] = _43
                // Column-major: m[2][2] = _33, m[2][3] = _43
                
                // Try row-major (standard DirectX convention)
                a2->projMat.m[2][2] = new_33;
                a2->projMat.m[3][2] = new_43;
                
                a2->projMatrixUnjittered.m[2][2] = new_33;
                a2->projMatrixUnjittered.m[3][2] = new_43;
                
                // Don't modify viewProjMat directly - it needs proper matrix multiply
                // The game will use these modified projection matrices
            }
            
            // Update depth range for reverse Z
            a2->viewDepthRange.x = 1.0f;  // Near maps to 1
            a2->viewDepthRange.y = 0.0f;  // Far maps to 0
        }
        
        static inline REL::Relocation<decltype(thunk)> func;
    };
    
    // =========================================================================  
    // Installation
    // =========================================================================
    
    void Install()
    {
        SKSE::log::info("===========================================");
        SKSE::log::info("LOD Flicker Fix - Reverse-Z Implementation");
        SKSE::log::info("Uses D3D11 vtable hooking (version-independent)");
        SKSE::log::info("===========================================");
        
        auto version = REL::Module::get().version();
        SKSE::log::info("Game version: {}.{}.{}.{}", 
            version.major(), version.minor(), version.patch(), version.build());
        
        SKSE::AllocTrampoline(128);
        
        auto& trampoline = SKSE::GetTrampoline();
        
        // Hook UpdateGPUCameraData_Finalise to modify projection matrix
        SKSE::log::info("Hooking UpdateGPUCameraData_Finalise...");
        
        auto updateCameraAddr = UpdateGPUCameraData_ID.address();
        SKSE::log::info("  Address: {:X}", updateCameraAddr);
        
        // Detour the function directly
        UpdateGPUCameraData_Hook::func = trampoline.write_branch<5>(
            updateCameraAddr,
            UpdateGPUCameraData_Hook::thunk
        );
        
        SKSE::log::info("===========================================");
        SKSE::log::info("LOD Flicker Fix hooks installed!");
        SKSE::log::info("  - UpdateGPUCameraData hooked (projection matrix)");
        SKSE::log::info("  - D3D11 vtable hooks will install on first frame:");
        SKSE::log::info("    - ClearDepthStencilView (depth clear 1.0 -> 0.0)");
        SKSE::log::info("    - OMSetDepthStencilState (LESS -> GREATER)");
        SKSE::log::info("===========================================");
    }
}

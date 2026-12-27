#pragma once

#include <dxgi1_2.h>

namespace Overlay {
    HRESULT present(IDXGISwapChain* chain, UINT interval, UINT flags);
    void shutdown();
}

namespace Menu {
    void initialize();
    void prepareFont();
    bool handleKey(UINT key);
    bool visible();
    void draw(const DXGI_SWAP_CHAIN_DESC& desc, UINT interval, float presentRate);
}

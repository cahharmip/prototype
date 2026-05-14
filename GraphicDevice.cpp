#include "GraphicDevice.h"
#include "Window.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")

void GraphicDevice::CreateDevice(HWND hWnd)
{
    D3D_FEATURE_LEVEL levels[] = {
    D3D_FEATURE_LEVEL_11_1,
    D3D_FEATURE_LEVEL_11_0,
    D3D_FEATURE_LEVEL_10_1,
    D3D_FEATURE_LEVEL_10_0,
    D3D_FEATURE_LEVEL_9_3,
    D3D_FEATURE_LEVEL_9_2,
    D3D_FEATURE_LEVEL_9_1,
    };

    // This flag adds support for surfaces with a color-channel ordering different
    //from the API default. It is required for compatibility with DirectX2D.
    UINT deviceFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;

//#if defined(DEBUG) || defined(_DEBUG)
//    deviceFlags |= D3D11_CREATE_DEVICE_DEBUG;
//#endif

    //Create swap chain
    DXGI_SWAP_CHAIN_DESC swap_chain_desc;
    ZeroMemory(&swap_chain_desc, sizeof(DXGI_SWAP_CHAIN_DESC));
    swap_chain_desc.Windowed = true; //Sets the initial state of full-screen mode.
    swap_chain_desc.BufferCount = 2;
    swap_chain_desc.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    swap_chain_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swap_chain_desc.SampleDesc.Count = 1;
    swap_chain_desc.SampleDesc.Quality = 0;
    swap_chain_desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    swap_chain_desc.OutputWindow = hWnd;

    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        0,
        deviceFlags,
        levels,
        ARRAYSIZE(levels),
        D3D11_SDK_VERSION,
        &swap_chain_desc,
        &m_swap_chain,
        &m_device,
        &m_featureLevel,
        &m_context
    );

    if (FAILED(hr))
    {
        //Handle device interface creation failure if it occcurs.
        //For example, reduce the feature level requirement, or fail over.
        MessageBox(nullptr, L"D3D11CreateDevice failed", L"Error", MB_OK);
        return;
    }
    
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_back_buffer;
    hr = m_swap_chain->GetBuffer(
        0,
        __uuidof(ID3D11Texture2D),
        (void**)&m_back_buffer
        );
    
    if (FAILED(hr))
    {
        //Handle device interface creation failure if it occcurs.
        //For example, reduce the feature level requirement, or fail over.
        MessageBox(nullptr, L"ID3D11Texture2D failed", L"Error", MB_OK);
        return;
    }

    hr = m_device->CreateRenderTargetView(
        m_back_buffer.Get(),
        nullptr,
        m_render_target.GetAddressOf()
    );

    if (FAILED(hr))
    {
        //Handle device interface creation failure if it occcurs.
        //For example, reduce the feature level requirement, or fail over.
        MessageBox(nullptr, L"Create RenderTargetView failed", L"Error", MB_OK);
        return;
    }

    D3D11_TEXTURE2D_DESC texture2D_desc;
    m_back_buffer->GetDesc(&texture2D_desc);
    CD3D11_TEXTURE2D_DESC depthStencilDesc(
        DXGI_FORMAT_D24_UNORM_S8_UINT,
        static_cast<UINT> (texture2D_desc.Width),
        static_cast<UINT> (texture2D_desc.Height),
        1,// This depth stencil view has only one texture.
        1,// Use a single mipmap level.
        D3D11_BIND_DEPTH_STENCIL
    );

    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_depth_stencil;
    m_device->CreateTexture2D(
        &depthStencilDesc,
        nullptr,
        &m_depth_stencil
    );

    CD3D11_DEPTH_STENCIL_VIEW_DESC depthStencilViewDesc(D3D11_DSV_DIMENSION_TEXTURE2D);

    m_device->CreateDepthStencilView(
        m_depth_stencil.Get(),
        &depthStencilViewDesc,
        &m_depth_stencil_view
    );

    D3D11_VIEWPORT viewport;
    ZeroMemory(&viewport, sizeof(D3D11_VIEWPORT));
    viewport.Height = (float)texture2D_desc.Height;
    viewport.Width = (float)texture2D_desc.Width;
    viewport.MinDepth = 0;
    viewport.MaxDepth = 1;

    m_context->RSSetViewports(
        1,
        &viewport
    );
}

void GraphicDevice::BeginFrame()
{
    m_context->OMSetRenderTargets(
        1,
        m_render_target.GetAddressOf(),
        m_depth_stencil_view.Get());

    float clearColor[4] = { 0.1f, 0.3f, 0.1f, 1.0f }; // dark gray
    m_context->ClearRenderTargetView(
        m_render_target.Get(), clearColor);

    m_context->ClearDepthStencilView(
        m_depth_stencil_view.Get(),
        D3D11_CLEAR_DEPTH, 1.0f, 0);
}

void GraphicDevice::EndFrame()
{
    m_swap_chain->Present(1, 0);
}
#include "../pch.h"
#include "GraphicDevice.h"

bool GraphicDevice::CreateDevice(HWND hWnd)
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
    UINT deviceFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;

    // swap chain description
    DXGI_SWAP_CHAIN_DESC swap_chain_desc;
    ZeroMemory(&swap_chain_desc, sizeof(DXGI_SWAP_CHAIN_DESC));
    swap_chain_desc.Windowed = true; //Sets the initial state of full-screen mode.
    swap_chain_desc.BufferCount = 2;
    swap_chain_desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swap_chain_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swap_chain_desc.SampleDesc.Count = 1;
    swap_chain_desc.SampleDesc.Quality = 0;
    swap_chain_desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    swap_chain_desc.OutputWindow = hWnd;

    D3D_FEATURE_LEVEL m_featureLevel;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        0,
        deviceFlags,
        levels,
        ARRAYSIZE(levels),
        D3D11_SDK_VERSION,
        &swap_chain_desc,
        m_swap_chain.GetAddressOf(),
        m_device.GetAddressOf(),
        &m_featureLevel,
        m_context.GetAddressOf()
    );
    if (FAILED(hr))
    {
        MessageBox(nullptr, L"D3D11CreateDevice failed", L"Error", MB_OK);
        return false;
    }
    
    Microsoft::WRL::ComPtr<ID3D11Texture2D> back_buffer;
    hr = m_swap_chain->GetBuffer(
        0,
        __uuidof(ID3D11Texture2D),
        (void**)&back_buffer
        );
    if (FAILED(hr))
    {
        MessageBox(nullptr, L"Create back buffer failed", L"Error", MB_OK);
        return false;
    }

    hr = m_device->CreateRenderTargetView(
        back_buffer.Get(),
        nullptr,
        m_render_target.GetAddressOf()
    );
    if (FAILED(hr))
    {
        MessageBox(nullptr, L"Create RenderTargetView failed", L"Error", MB_OK);
        return false;
    }

    D3D11_TEXTURE2D_DESC texture2D_desc;
    back_buffer->GetDesc(&texture2D_desc);
    CD3D11_TEXTURE2D_DESC depthStencilDesc(
        DXGI_FORMAT_D24_UNORM_S8_UINT,
        static_cast<UINT> (texture2D_desc.Width),
        static_cast<UINT> (texture2D_desc.Height),
        1,// This depth stencil view has only one texture.
        1,// Use a single mipmap level.
        D3D11_BIND_DEPTH_STENCIL
    );

    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_depth_stencil;
    hr = m_device->CreateTexture2D(
        &depthStencilDesc,
        nullptr,
        &m_depth_stencil
    );
    if (FAILED(hr))
    {
        MessageBox(nullptr, L"CreateTexture2D failed", L"Error", MB_OK);
        return false;
    }

    CD3D11_DEPTH_STENCIL_VIEW_DESC depthStencilViewDesc(D3D11_DSV_DIMENSION_TEXTURE2D);

    hr = m_device->CreateDepthStencilView(
        m_depth_stencil.Get(),
        &depthStencilViewDesc,
        &m_depth_stencil_view
    );
    if (FAILED(hr))
    {
        MessageBox(nullptr, L"CreateDepthStencilView failed", L"Error", MB_OK);
        return false;
    }

    D3D11_VIEWPORT viewport;
    ZeroMemory(&viewport, sizeof(D3D11_VIEWPORT));
    viewport.Height = (float)texture2D_desc.Height;
    viewport.Width = (float)texture2D_desc.Width;
    viewport.MinDepth = 0;
    viewport.MaxDepth = 1;

    // Create Blend state to show alpha
    D3D11_BLEND_DESC blendDesc = {};
    blendDesc.RenderTarget[0].BlendEnable = TRUE;
    blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
    blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

    m_device->CreateBlendState(&blendDesc, &m_blendState);
    m_context->RSSetViewports(
        1,
        &viewport
    );
    m_context->OMSetBlendState(m_blendState.Get(), nullptr, 0xFFFFFFFF);

    return true;
}

void GraphicDevice::BeginFrame() //Clear previous scene view
{
    m_context->OMSetRenderTargets(
        1,
        m_render_target.GetAddressOf(),
        m_depth_stencil_view.Get());

    float clearColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f }; // black (the title's background; the arena draws its skybox over it)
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
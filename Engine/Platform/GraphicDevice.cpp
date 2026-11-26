#include "../pch.h"
#include "GraphicDevice.h"
#include "../Core/PostProcess.h"
#include "../Core/GpuProfiler.h"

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

    m_back_buffer = back_buffer;
    D3D11_TEXTURE2D_DESC texture2D_desc;
    back_buffer->GetDesc(&texture2D_desc);

    // MSAA x4 if the GPU supports it for this format (D3D11 requires 4x for RGBA16F on feature level 11), else 1
    UINT quality = 0;
    m_sampleCount = (SUCCEEDED(m_device->CheckMultisampleQualityLevels(kSceneFormat, kMsaaSamples, &quality)) && quality > 0)
        ? kMsaaSamples : 1;

    // the colour target the scene draws into: multisampled HDR (float), same size as the back buffer
    CD3D11_TEXTURE2D_DESC colorDesc(kSceneFormat, texture2D_desc.Width, texture2D_desc.Height,
        1, 1, D3D11_BIND_RENDER_TARGET, D3D11_USAGE_DEFAULT, 0, m_sampleCount, 0);
    hr = m_device->CreateTexture2D(&colorDesc, nullptr, &m_msaa_color);
    if (FAILED(hr))
    {
        MessageBox(nullptr, L"Create MSAA colour target failed", L"Error", MB_OK);
        return false;
    }
    CD3D11_RENDER_TARGET_VIEW_DESC rtvDesc(m_sampleCount > 1 ? D3D11_RTV_DIMENSION_TEXTURE2DMS : D3D11_RTV_DIMENSION_TEXTURE2D);
    hr = m_device->CreateRenderTargetView(
        m_msaa_color.Get(),
        &rtvDesc,
        m_render_target.GetAddressOf()
    );
    if (FAILED(hr))
    {
        MessageBox(nullptr, L"Create RenderTargetView failed", L"Error", MB_OK);
        return false;
    }

    // R01: single-sample HDR copy the tone map reads (MSAA resolves into it), and a view to draw on the back buffer
    CD3D11_TEXTURE2D_DESC resolvedDesc(kSceneFormat, texture2D_desc.Width, texture2D_desc.Height,
        1, 1, D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_DEFAULT, 0, 1, 0);
    if (FAILED(m_device->CreateTexture2D(&resolvedDesc, nullptr, &m_hdr_resolved)) ||
        FAILED(m_device->CreateShaderResourceView(m_hdr_resolved.Get(), nullptr, &m_hdr_srv)) ||
        FAILED(m_device->CreateRenderTargetView(m_back_buffer.Get(), nullptr, &m_back_rtv)))
    {
        MessageBox(nullptr, L"Create HDR resolve target failed", L"Error", MB_OK);
        return false;
    }
    GpuProfiler::Get().Init(m_device.Get()); // render debug timings; without it the game still runs

    // the depth buffer must have the same sample count as the colour target
    // R08: typeless, so the post passes can READ it (depth of field, light shafts) as R24 after the scene
    CD3D11_TEXTURE2D_DESC depthStencilDesc(
        DXGI_FORMAT_R24G8_TYPELESS,
        static_cast<UINT> (texture2D_desc.Width),
        static_cast<UINT> (texture2D_desc.Height),
        1,// This depth stencil view has only one texture.
        1,// Use a single mipmap level.
        D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE,
        D3D11_USAGE_DEFAULT, 0,
        m_sampleCount, 0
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

    CD3D11_DEPTH_STENCIL_VIEW_DESC depthStencilViewDesc(m_sampleCount > 1 ? D3D11_DSV_DIMENSION_TEXTURE2DMS : D3D11_DSV_DIMENSION_TEXTURE2D,
        DXGI_FORMAT_D24_UNORM_S8_UINT);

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
    CD3D11_SHADER_RESOURCE_VIEW_DESC depthSrvDesc(m_sampleCount > 1 ? D3D11_SRV_DIMENSION_TEXTURE2DMS : D3D11_SRV_DIMENSION_TEXTURE2D,
        DXGI_FORMAT_R24_UNORM_X8_TYPELESS);
    if (FAILED(m_device->CreateShaderResourceView(m_depth_stencil.Get(), &depthSrvDesc, &m_depth_srv)))
    {
        MessageBox(nullptr, L"Create depth SRV failed", L"Error", MB_OK);
        return false;
    }
    if (!PostProcess::Get().Init(m_device.Get(), texture2D_desc.Width, texture2D_desc.Height, m_sampleCount)) return false;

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
    m_context->OMSetBlendState(m_blendState.Get(), nullptr, 0xFFFFFFFF); // the tone map pass left blending off

    float clearColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f }; // black (the title's background; the arena draws its skybox over it)
    m_context->ClearRenderTargetView(
        m_render_target.Get(), clearColor);

    m_context->ClearDepthStencilView(
        m_depth_stencil_view.Get(),
        D3D11_CLEAR_DEPTH, 1.0f, 0);
}

void GraphicDevice::ResolveAndToneMap()
{
    // MSAA resolve: each pixel's samples averaged (a lit sliver covering 1 of 4 samples becomes a quarter-bright
    // blend instead of a full-bright dot). Now into the HDR copy, not the back buffer: the tone map comes after.
    if (m_sampleCount > 1) m_context->ResolveSubresource(m_hdr_resolved.Get(), 0, m_msaa_color.Get(), 0, kSceneFormat);
    else m_context->CopyResource(m_hdr_resolved.Get(), m_msaa_color.Get()); // no MSAA: a resolve needs a multisampled source

    // bloom passes, then the final pass onto the back buffer; it stays bound: ImGui draws there next, no depth
    PostProcess::Get().Apply(m_context.Get(), m_hdr_srv.Get(), m_depth_srv.Get(), m_back_rtv.Get());
    GpuProfiler::Get().Mark(m_context.Get(), "Resolve + bloom + grade + tone map");
}

void GraphicDevice::EndFrame()
{
    m_swap_chain->Present(1, 0);
}
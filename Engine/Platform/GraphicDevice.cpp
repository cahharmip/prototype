#include "../pch.h"
#include "GraphicDevice.h"
#include "../Core/Headless.h"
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

    UINT deviceFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;

    DXGI_SWAP_CHAIN_DESC swap_chain_desc;
    ZeroMemory(&swap_chain_desc, sizeof(DXGI_SWAP_CHAIN_DESC));
    swap_chain_desc.Windowed = true;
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

    UINT quality = 0;
    m_sampleCount = (SUCCEEDED(m_device->CheckMultisampleQualityLevels(kSceneFormat, kMsaaSamples, &quality)) && quality > 0)
        ? kMsaaSamples : 1;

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
    m_context->OMSetBlendState(m_blendState.Get(), nullptr, 0xFFFFFFFF);
    GpuProfiler::Get().Init(m_device.Get());

    DXGI_SWAP_CHAIN_DESC made;
    m_swap_chain->GetDesc(&made);
    return CreateTargets(made.BufferDesc.Width, made.BufferDesc.Height);
}

bool GraphicDevice::CreateTargets(UINT width, UINT height)
{
    m_width = width; m_height = height;
    if (FAILED(m_swap_chain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)m_back_buffer.ReleaseAndGetAddressOf())))
    {
        MessageBox(nullptr, L"Create back buffer failed", L"Error", MB_OK);
        return false;
    }

    CD3D11_TEXTURE2D_DESC colorDesc(kSceneFormat, width, height, 1, 1, D3D11_BIND_RENDER_TARGET, D3D11_USAGE_DEFAULT, 0, m_sampleCount, 0);
    CD3D11_RENDER_TARGET_VIEW_DESC rtvDesc(m_sampleCount > 1 ? D3D11_RTV_DIMENSION_TEXTURE2DMS : D3D11_RTV_DIMENSION_TEXTURE2D);
    if (FAILED(m_device->CreateTexture2D(&colorDesc, nullptr, &m_msaa_color)) ||
        FAILED(m_device->CreateRenderTargetView(m_msaa_color.Get(), &rtvDesc, &m_render_target)))
    {
        MessageBox(nullptr, L"Create MSAA colour target failed", L"Error", MB_OK);
        return false;
    }

    CD3D11_TEXTURE2D_DESC resolvedDesc(kSceneFormat, width, height, 1, 1, D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_DEFAULT, 0, 1, 0);
    if (FAILED(m_device->CreateTexture2D(&resolvedDesc, nullptr, &m_hdr_resolved)) ||
        FAILED(m_device->CreateShaderResourceView(m_hdr_resolved.Get(), nullptr, &m_hdr_srv)) ||
        FAILED(m_device->CreateRenderTargetView(m_back_buffer.Get(), nullptr, &m_back_rtv)))
    {
        MessageBox(nullptr, L"Create HDR resolve target failed", L"Error", MB_OK);
        return false;
    }

    CD3D11_TEXTURE2D_DESC depthDesc(DXGI_FORMAT_R24G8_TYPELESS, width, height, 1, 1,
        D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_DEFAULT, 0, m_sampleCount, 0);
    CD3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc(m_sampleCount > 1 ? D3D11_DSV_DIMENSION_TEXTURE2DMS : D3D11_DSV_DIMENSION_TEXTURE2D,
        DXGI_FORMAT_D24_UNORM_S8_UINT);
    CD3D11_DEPTH_STENCIL_VIEW_DESC readOnlyDesc = dsvDesc;
    readOnlyDesc.Flags = D3D11_DSV_READ_ONLY_DEPTH | D3D11_DSV_READ_ONLY_STENCIL;
    CD3D11_SHADER_RESOURCE_VIEW_DESC depthSrvDesc(m_sampleCount > 1 ? D3D11_SRV_DIMENSION_TEXTURE2DMS : D3D11_SRV_DIMENSION_TEXTURE2D,
        DXGI_FORMAT_R24_UNORM_X8_TYPELESS);
    if (FAILED(m_device->CreateTexture2D(&depthDesc, nullptr, &m_depth_stencil)) ||
        FAILED(m_device->CreateDepthStencilView(m_depth_stencil.Get(), &dsvDesc, &m_depth_stencil_view)) ||
        FAILED(m_device->CreateShaderResourceView(m_depth_stencil.Get(), &depthSrvDesc, &m_depth_srv)) ||
        FAILED(m_device->CreateDepthStencilView(m_depth_stencil.Get(), &readOnlyDesc, &m_depth_readonly_view)))
    {
        MessageBox(nullptr, L"Create depth buffer failed", L"Error", MB_OK);
        return false;
    }

    D3D11_VIEWPORT viewport{ 0.0f, 0.0f, (float)width, (float)height, 0.0f, 1.0f };
    m_context->RSSetViewports(1, &viewport);
    return true;
}

void GraphicDevice::ReleaseTargets()
{
    m_context->OMSetRenderTargets(0, nullptr, nullptr);
    m_context->ClearState();
    m_back_rtv.Reset(); m_back_buffer.Reset();
    m_render_target.Reset(); m_msaa_color.Reset();
    m_hdr_srv.Reset(); m_hdr_resolved.Reset();
    m_depth_srv.Reset(); m_depth_readonly_view.Reset(); m_depth_stencil_view.Reset(); m_depth_stencil.Reset();
    m_context->Flush();
}

GraphicDevice::ResizeResult GraphicDevice::Resize(UINT width, UINT height)
{
    if (width == 0 || height == 0 || (width == m_width && height == m_height)) return ResizeResult::Unchanged;
    const UINT oldWidth = m_width, oldHeight = m_height;
    ReleaseTargets();
    if (FAILED(m_swap_chain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0)))
    {
        const bool restored = CreateTargets(oldWidth, oldHeight);
        m_context->OMSetBlendState(m_blendState.Get(), nullptr, 0xFFFFFFFF);
        MessageBox(nullptr, restored ? L"ResizeBuffers failed: kept the old size" : L"ResizeBuffers failed and the old targets could not be rebuilt",
            L"Error", MB_OK);
        return ResizeResult::Failed;
    }
    m_context->OMSetBlendState(m_blendState.Get(), nullptr, 0xFFFFFFFF);
    if (!CreateTargets(width, height))
    {
        m_width = m_height = 0;
        return ResizeResult::Failed;
    }
    return ResizeResult::Resized;
}

void GraphicDevice::BeginFrame()
{
    m_context->OMSetRenderTargets(1, m_render_target.GetAddressOf(), m_depth_stencil_view.Get());
    m_context->OMSetBlendState(m_blendState.Get(), nullptr, 0xFFFFFFFF);
    D3D11_VIEWPORT viewport{ 0.0f, 0.0f, (float)m_width, (float)m_height, 0.0f, 1.0f };
    m_context->RSSetViewports(1, &viewport);

    float clearColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    m_context->ClearRenderTargetView(m_render_target.Get(), clearColor);
    m_context->ClearDepthStencilView(m_depth_stencil_view.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
}

void GraphicDevice::ResolveScene()
{
    if (m_sampleCount > 1) m_context->ResolveSubresource(m_hdr_resolved.Get(), 0, m_msaa_color.Get(), 0, kSceneFormat);
    else m_context->CopyResource(m_hdr_resolved.Get(), m_msaa_color.Get());
}

void GraphicDevice::EndFrame()
{
    m_swap_chain->Present(Headless::Active() ? 0 : 1, 0);
}

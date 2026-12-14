/*
 * Copyright (c) 2026, Aliaksandr Kalenik <kalenik.aliaksandr@gmail.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <LibGfx/D3DSharedTexture.h>
#include <LibGfx/Direct3DContext.h>

#ifdef USE_DIRECTX

#    include <AK/Windows.h>
#    include <d3d11.h>
#    include <d3d12.h>
#    include <dxgi1_2.h>

#    include <wrl/client.h>

namespace Gfx {

using Microsoft::WRL::ComPtr;

D3DSharedTexture::D3DSharedTexture(ID3D12Resource* resource, Core::Handle shared_handle, IntSize size)
    : m_resource(resource)
    , m_shared_handle(move(shared_handle))
    , m_size(size)
{
}

D3DSharedTexture::~D3DSharedTexture()
{
    m_resource->Release();
}

ErrorOr<NonnullRefPtr<D3DSharedTexture>> D3DSharedTexture::create(Direct3DContext& context, IntSize size)
{
    VERIFY(!size.is_empty());

    // DirectComposition shows only textures that Direct3D 11 made: the desktop window manager can fault the GPU reading
    // one that Direct3D 12 made, which resets the GPU and blanks the screen. So the texture is made on Direct3D 11, and
    // Skia paints into it on Direct3D 12.
    auto* d3d11_device = TRY(context.d3d11_device());
    D3D11_TEXTURE2D_DESC texture_description {};
    texture_description.Width = size.width();
    texture_description.Height = size.height();
    texture_description.MipLevels = 1;
    texture_description.ArraySize = 1;
    texture_description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    texture_description.SampleDesc.Count = 1;
    texture_description.Usage = D3D11_USAGE_DEFAULT;
    texture_description.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    texture_description.MiscFlags = D3D11_RESOURCE_MISC_SHARED | D3D11_RESOURCE_MISC_SHARED_NTHANDLE;

    ComPtr<ID3D11Texture2D> texture;
    auto hr = d3d11_device->CreateTexture2D(&texture_description, nullptr, &texture);
    if (FAILED(hr))
        return Error::from_windows_error(hr);

    ComPtr<IDXGIResource1> dxgi_resource;
    hr = texture.As(&dxgi_resource);
    if (FAILED(hr))
        return Error::from_windows_error(hr);

    HANDLE shared_handle = nullptr;
    hr = dxgi_resource->CreateSharedHandle(nullptr, DXGI_SHARED_RESOURCE_READ | DXGI_SHARED_RESOURCE_WRITE, nullptr, &shared_handle);
    if (FAILED(hr))
        return Error::from_windows_error(hr);
    auto handle = Core::Handle::adopt(shared_handle);

    // Shared without a keyed mutex, the texture opens with simultaneous access, as the UI process and the window server
    // read it.
    ComPtr<ID3D12Resource> resource;
    hr = context.device()->OpenSharedHandle(shared_handle, IID_PPV_ARGS(&resource));
    if (FAILED(hr))
        return Error::from_windows_error(hr);

    return adopt_ref(*new D3DSharedTexture(resource.Detach(), move(handle), size));
}

}

#endif

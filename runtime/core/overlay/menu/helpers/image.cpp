#define STBI_NO_THREAD_LOCALS
#define STB_IMAGE_IMPLEMENTATION
#include <core/deps/stb/stb_image.h>

#include <d3d11.h>
#include "image.h"

namespace overlay { namespace context { extern ID3D11Device* device; } }

ImTextureID c_image::load(const unsigned char* bytes, int len)
{
    int w = 0, h = 0, c = 0;
    unsigned char* data = stbi_load_from_memory(bytes, len, &w, &h, &c, 4);
    if (!data)
        return nullptr;

    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width            = (UINT)w;
    desc.Height           = (UINT)h;
    desc.MipLevels        = 0;
    desc.ArraySize        = 1;
    desc.Format           = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage            = D3D11_USAGE_DEFAULT;
    desc.BindFlags        = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    desc.MiscFlags        = D3D11_RESOURCE_MISC_GENERATE_MIPS;

    ID3D11Texture2D*          tex = nullptr;
    ID3D11ShaderResourceView* srv = nullptr;

    if (overlay::context::device && SUCCEEDED(overlay::context::device->CreateTexture2D(&desc, nullptr, &tex)))
    {
        ID3D11DeviceContext* ctx = nullptr;
        overlay::context::device->GetImmediateContext(&ctx);

        if (ctx)
        {
            ctx->UpdateSubresource(tex, 0, nullptr, data, (UINT)(w * 4), 0);

            D3D11_SHADER_RESOURCE_VIEW_DESC srv_desc = {};
            srv_desc.Format                    = DXGI_FORMAT_R8G8B8A8_UNORM;
            srv_desc.ViewDimension             = D3D11_SRV_DIMENSION_TEXTURE2D;
            srv_desc.Texture2D.MipLevels       = (UINT)-1;
            srv_desc.Texture2D.MostDetailedMip = 0;
            if (FAILED(overlay::context::device->CreateShaderResourceView(tex, &srv_desc, &srv)))
                srv = nullptr;

            if (srv) ctx->GenerateMips(srv);
            ctx->Release();
        }
        tex->Release();
    }

    stbi_image_free(data);
    return (ImTextureID)srv;
}

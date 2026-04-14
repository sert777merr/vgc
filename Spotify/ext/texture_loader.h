#pragma once

// Texture loading helper using stb_image - replaces D3DX11CreateShaderResourceViewFromMemory
// This eliminates the dependency on legacy DirectX SDK (June 2010)

#include <d3d11.h>
#include "stb_image.h"


// Load texture from memory using stb_image
// Replacement for D3DX11CreateShaderResourceViewFromMemory
inline bool LoadTextureFromMemory(
    ID3D11Device* device,
    const unsigned char* data,
    size_t dataSize,
    ID3D11ShaderResourceView** outSRV,
    int* outWidth = nullptr,
    int* outHeight = nullptr)
{
    if (!device || !data || !outSRV)
        return false;

    // Load image data from memory
    int width = 0, height = 0, channels = 0;
    unsigned char* imageData = stbi_load_from_memory(data, (int)dataSize, &width, &height, &channels, 4);
    
    if (!imageData)
        return false;

    // Create texture description
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags = 0;

    // Setup initial data
    D3D11_SUBRESOURCE_DATA subResource = {};
    subResource.pSysMem = imageData;
    subResource.SysMemPitch = width * 4;

    // Create texture
    ID3D11Texture2D* pTexture = nullptr;
    HRESULT hr = device->CreateTexture2D(&desc, &subResource, &pTexture);
    
    if (FAILED(hr))
    {
        stbi_image_free(imageData);
        return false;
    }

    // Create shader resource view
    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1;

    hr = device->CreateShaderResourceView(pTexture, &srvDesc, outSRV);
    pTexture->Release();
    
    stbi_image_free(imageData);

    if (FAILED(hr))
        return false;

    // Output dimensions if requested
    if (outWidth)
        *outWidth = width;
    if (outHeight)
        *outHeight = height;

    return true;
}

// Load texture from file using stb_image
inline bool LoadTextureFromFile(
    ID3D11Device* device,
    const char* filename,
    ID3D11ShaderResourceView** outSRV,
    int* outWidth = nullptr,
    int* outHeight = nullptr)
{
    if (!device || !filename || !outSRV)
        return false;

    int width = 0, height = 0, channels = 0;
    unsigned char* imageData = stbi_load(filename, &width, &height, &channels, 4);
    
    if (!imageData)
        return false;

    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags = 0;

    D3D11_SUBRESOURCE_DATA subResource = {};
    subResource.pSysMem = imageData;
    subResource.SysMemPitch = width * 4;

    ID3D11Texture2D* pTexture = nullptr;
    HRESULT hr = device->CreateTexture2D(&desc, &subResource, &pTexture);
    
    if (FAILED(hr)) {
        stbi_image_free(imageData);
        return false;
    }

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1;

    hr = device->CreateShaderResourceView(pTexture, &srvDesc, outSRV);
    pTexture->Release();
    stbi_image_free(imageData);

    if (FAILED(hr)) return false;
    if (outWidth) *outWidth = width;
    if (outHeight) *outHeight = height;

    return true;
}

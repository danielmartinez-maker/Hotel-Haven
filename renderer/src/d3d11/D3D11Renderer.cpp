#include "d3d11/D3D11Renderer.h"

#include <d3dcompiler.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <limits>
#include <sstream>
#include <string_view>

namespace hh::renderer {
namespace {

constexpr std::size_t kMaxInstancesPerDraw = 16'384;
constexpr UINT kCubeIndexCount = 36;
constexpr float kCutawayHeightFactor = 0.35f;

std::string hresultError(std::string_view operation, HRESULT result) {
    std::ostringstream stream;
    stream << operation << " failed (HRESULT 0x" << std::hex << std::uppercase
           << static_cast<unsigned long>(result) << ')';
    return stream.str();
}

constexpr UINT kShadowMapSize = 2048;

DirectX::XMVECTOR sunDirection() {
    return DirectX::XMVector3Normalize(DirectX::XMVectorSet(-0.55f, 0.95f, -0.12f, 0.0f));
}

// Covers what the camera can see, moving in whole shadow texels so edges do
// not shimmer while the view pans.
DirectX::XMMATRIX lightMatrix(const OrthoCamera& camera) {
    const float pitch = DirectX::XMConvertToRadians(camera.pitchDegrees());
    const float halfWidth = camera.orthoHeight() * camera.aspectRatio() * 0.5f;
    const float halfDepth = camera.orthoHeight() * 0.5f / std::max(std::sin(pitch), 0.2f);
    const float radius = std::sqrt(halfWidth * halfWidth + halfDepth * halfDepth) + 4.0f;
    const float texel = 2.0f * radius / static_cast<float>(kShadowMapSize);
    const Vec3 target = camera.target();

    const DirectX::XMMATRIX rotation = DirectX::XMMatrixLookAtLH(
        sunDirection(), DirectX::XMVectorZero(), DirectX::XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f));
    DirectX::XMFLOAT3 center{};
    DirectX::XMStoreFloat3(&center, DirectX::XMVector3TransformCoord(
        DirectX::XMVectorSet(target.x, target.y, target.z, 1.0f), rotation));
    const float x = std::round(center.x / texel) * texel;
    const float y = std::round(center.y / texel) * texel;
    const float depth = radius + 40.0f;
    return DirectX::XMMatrixMultiply(rotation, DirectX::XMMatrixOrthographicOffCenterLH(
        x - radius, x + radius, y - radius, y + radius, center.z - depth, center.z + depth));
}

RendererResult compileShader(
    const std::filesystem::path& path,
    const char* entryPoint,
    const char* target,
    Microsoft::WRL::ComPtr<ID3DBlob>& output) {
    Microsoft::WRL::ComPtr<ID3DBlob> diagnostics;
    const HRESULT result = D3DCompileFromFile(
        path.c_str(),
        nullptr,
        D3D_COMPILE_STANDARD_FILE_INCLUDE,
        entryPoint,
        target,
        D3DCOMPILE_ENABLE_STRICTNESS,
        0,
        output.GetAddressOf(),
        diagnostics.GetAddressOf());

    if (SUCCEEDED(result)) {
        return RendererResult::success();
    }

    std::string message = hresultError(std::string("D3DCompileFromFile(") + entryPoint + ')', result);
    if (diagnostics != nullptr && diagnostics->GetBufferPointer() != nullptr) {
        message += ": ";
        message.append(
            static_cast<const char*>(diagnostics->GetBufferPointer()),
            diagnostics->GetBufferSize());
    }
    return RendererResult::failure(std::move(message));
}

}  // namespace

struct D3D11Renderer::Vertex {
    DirectX::XMFLOAT3 position;
};

struct D3D11Renderer::InstanceData {
    DirectX::XMFLOAT4 world0;
    DirectX::XMFLOAT4 world1;
    DirectX::XMFLOAT4 world2;
    DirectX::XMFLOAT4 world3;
    DirectX::XMFLOAT4 color;
};

struct D3D11Renderer::CameraConstants {
    DirectX::XMFLOAT4X4 viewProjection;
    DirectX::XMFLOAT4X4 lightViewProjection;
    DirectX::XMFLOAT4 toSun;
    DirectX::XMFLOAT4 toViewer;
    DirectX::XMFLOAT4 shadowInfo;
};

struct D3D11Renderer::MeshGpuVertex {
    DirectX::XMFLOAT3 position;
    DirectX::XMFLOAT3 normal;
};

struct D3D11Renderer::MeshConstants {
    DirectX::XMFLOAT4X4 world;
    DirectX::XMFLOAT4X4 normalWorld;
    DirectX::XMFLOAT4 color;
};

D3D11Renderer::~D3D11Renderer() {
    shutdown();
}

RendererResult D3D11Renderer::initialize(
    HWND window,
    std::uint32_t width,
    std::uint32_t height,
    const std::filesystem::path& shaderPath,
    bool softwareDevice) {
    shutdown();

    DXGI_SWAP_CHAIN_DESC swapDescription{};
    swapDescription.BufferDesc.Width = std::max(width, 1u);
    swapDescription.BufferDesc.Height = std::max(height, 1u);
    swapDescription.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swapDescription.BufferDesc.RefreshRate.Numerator = 0;
    swapDescription.BufferDesc.RefreshRate.Denominator = 1;
    swapDescription.SampleDesc.Count = 1;
    swapDescription.SampleDesc.Quality = 0;
    swapDescription.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swapDescription.BufferCount = 2;
    swapDescription.OutputWindow = window;
    swapDescription.Windowed = TRUE;
    swapDescription.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    HRESULT deviceResult = D3D11CreateDeviceAndSwapChain(
        nullptr,
        softwareDevice ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        nullptr,
        0,
        D3D11_SDK_VERSION,
        &swapDescription,
        swapChain_.GetAddressOf(),
        device_.GetAddressOf(),
        nullptr,
        context_.GetAddressOf());

    if (FAILED(deviceResult) && !softwareDevice) {
        // Remote desktops and machines without a supported GPU can still run
        // the same renderer through Windows' software D3D11 implementation.
        swapChain_.Reset();
        device_.Reset();
        context_.Reset();
        deviceResult = D3D11CreateDeviceAndSwapChain(
            nullptr,
            D3D_DRIVER_TYPE_WARP,
            nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT,
            nullptr,
            0,
            D3D11_SDK_VERSION,
            &swapDescription,
            swapChain_.GetAddressOf(),
            device_.GetAddressOf(),
            nullptr,
            context_.GetAddressOf());
    }
    if (FAILED(deviceResult)) {
        return RendererResult::failure(hresultError("D3D11CreateDeviceAndSwapChain", deviceResult));
    }

    RendererResult result = createGeometryResources();
    if (!result) {
        shutdown();
        return result;
    }

    result = createShaderResources(shaderPath);
    if (!result) {
        shutdown();
        return result;
    }

    result = createPipelineStates();
    if (!result) {
        shutdown();
        return result;
    }

    result = createShadowResources();
    if (!result) {
        shutdown();
        return result;
    }

    result = createSizeDependentResources(width, height);
    if (!result) {
        shutdown();
        return result;
    }

    return RendererResult::success();
}

RendererResult D3D11Renderer::createSizeDependentResources(
    std::uint32_t width,
    std::uint32_t height) {
    width_ = width;
    height_ = height;

    if (width == 0 || height == 0) {
        return RendererResult::success();
    }

    const HRESULT bufferResult = swapChain_->GetBuffer(
        0, IID_PPV_ARGS(backBuffer_.ReleaseAndGetAddressOf()));
    if (FAILED(bufferResult)) {
        return RendererResult::failure(hresultError("IDXGISwapChain::GetBuffer", bufferResult));
    }

    // Both the colour and the depth format have to support the sample count.
    UINT samples = 4;
    UINT colorLevels = 0;
    UINT depthLevels = 0;
    if (FAILED(device_->CheckMultisampleQualityLevels(
            DXGI_FORMAT_R8G8B8A8_UNORM, samples, &colorLevels)) ||
        FAILED(device_->CheckMultisampleQualityLevels(
            DXGI_FORMAT_D24_UNORM_S8_UINT, samples, &depthLevels)) ||
        colorLevels == 0 || depthLevels == 0) {
        samples = 1;
    }
    if (samples > 1) {
        D3D11_TEXTURE2D_DESC colorDescription{};
        colorDescription.Width = width;
        colorDescription.Height = height;
        colorDescription.MipLevels = 1;
        colorDescription.ArraySize = 1;
        colorDescription.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        colorDescription.SampleDesc.Count = samples;
        colorDescription.Usage = D3D11_USAGE_DEFAULT;
        colorDescription.BindFlags = D3D11_BIND_RENDER_TARGET;
        const HRESULT colorResult = device_->CreateTexture2D(
            &colorDescription, nullptr, sampledColor_.ReleaseAndGetAddressOf());
        if (FAILED(colorResult)) {
            return RendererResult::failure(hresultError("ID3D11Device::CreateTexture2D(color)", colorResult));
        }
    }

    const HRESULT targetResult = device_->CreateRenderTargetView(
        sampledColor_ ? sampledColor_.Get() : backBuffer_.Get(),
        nullptr, renderTargetView_.GetAddressOf());
    if (FAILED(targetResult)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateRenderTargetView", targetResult));
    }

    D3D11_TEXTURE2D_DESC depthDescription{};
    depthDescription.Width = width;
    depthDescription.Height = height;
    depthDescription.MipLevels = 1;
    depthDescription.ArraySize = 1;
    depthDescription.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    depthDescription.SampleDesc.Count = samples;
    depthDescription.SampleDesc.Quality = 0;
    depthDescription.Usage = D3D11_USAGE_DEFAULT;
    depthDescription.BindFlags = D3D11_BIND_DEPTH_STENCIL;

    const HRESULT depthTextureResult = device_->CreateTexture2D(
        &depthDescription, nullptr, depthTexture_.GetAddressOf());
    if (FAILED(depthTextureResult)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateTexture2D(depth)", depthTextureResult));
    }

    const HRESULT depthViewResult = device_->CreateDepthStencilView(
        depthTexture_.Get(), nullptr, depthStencilView_.GetAddressOf());
    if (FAILED(depthViewResult)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateDepthStencilView", depthViewResult));
    }

    viewport_.TopLeftX = 0.0f;
    viewport_.TopLeftY = 0.0f;
    viewport_.Width = static_cast<float>(width);
    viewport_.Height = static_cast<float>(height);
    viewport_.MinDepth = 0.0f;
    viewport_.MaxDepth = 1.0f;
    return RendererResult::success();
}

RendererResult D3D11Renderer::resize(std::uint32_t width, std::uint32_t height) {
    if (device_ == nullptr || swapChain_ == nullptr) {
        return RendererResult::failure("resize called before renderer initialization");
    }

    if (context_ != nullptr) {
        context_->OMSetRenderTargets(0, nullptr, nullptr);
    }
    renderTargetView_.Reset();
    sampledColor_.Reset();
    backBuffer_.Reset();
    depthStencilView_.Reset();
    depthTexture_.Reset();
    width_ = width;
    height_ = height;

    if (width == 0 || height == 0) {
        return RendererResult::success();
    }

    const HRESULT resizeResult = swapChain_->ResizeBuffers(
        0, width, height, DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(resizeResult)) {
        return RendererResult::failure(hresultError("IDXGISwapChain::ResizeBuffers", resizeResult));
    }

    return createSizeDependentResources(width, height);
}

RendererResult D3D11Renderer::createGeometryResources() {
    const std::array<Vertex, 8> vertices{{
        {{-0.5f, -0.5f, -0.5f}},
        {{-0.5f,  0.5f, -0.5f}},
        {{ 0.5f,  0.5f, -0.5f}},
        {{ 0.5f, -0.5f, -0.5f}},
        {{-0.5f, -0.5f,  0.5f}},
        {{-0.5f,  0.5f,  0.5f}},
        {{ 0.5f,  0.5f,  0.5f}},
        {{ 0.5f, -0.5f,  0.5f}},
    }};

    const std::array<std::uint16_t, kCubeIndexCount> indices{{
        0, 1, 2, 0, 2, 3,
        4, 7, 6, 4, 6, 5,
        4, 5, 1, 4, 1, 0,
        3, 2, 6, 3, 6, 7,
        1, 5, 6, 1, 6, 2,
        4, 0, 3, 4, 3, 7,
    }};

    D3D11_BUFFER_DESC vertexDescription{};
    vertexDescription.ByteWidth = static_cast<UINT>(sizeof(vertices));
    vertexDescription.Usage = D3D11_USAGE_IMMUTABLE;
    vertexDescription.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA vertexData{};
    vertexData.pSysMem = vertices.data();
    const HRESULT vertexResult = device_->CreateBuffer(
        &vertexDescription, &vertexData, cubeVertexBuffer_.GetAddressOf());
    if (FAILED(vertexResult)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateBuffer(cube vertex)", vertexResult));
    }

    D3D11_BUFFER_DESC indexDescription{};
    indexDescription.ByteWidth = static_cast<UINT>(sizeof(indices));
    indexDescription.Usage = D3D11_USAGE_IMMUTABLE;
    indexDescription.BindFlags = D3D11_BIND_INDEX_BUFFER;
    D3D11_SUBRESOURCE_DATA indexData{};
    indexData.pSysMem = indices.data();
    const HRESULT indexResult = device_->CreateBuffer(
        &indexDescription, &indexData, cubeIndexBuffer_.GetAddressOf());
    if (FAILED(indexResult)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateBuffer(cube index)", indexResult));
    }

    D3D11_BUFFER_DESC instanceDescription{};
    instanceDescription.ByteWidth = static_cast<UINT>(sizeof(InstanceData) * kMaxInstancesPerDraw);
    instanceDescription.Usage = D3D11_USAGE_DYNAMIC;
    instanceDescription.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    instanceDescription.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    const HRESULT instanceResult = device_->CreateBuffer(
        &instanceDescription, nullptr, instanceBuffer_.GetAddressOf());
    if (FAILED(instanceResult)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateBuffer(instance)", instanceResult));
    }

    D3D11_BUFFER_DESC cameraDescription{};
    cameraDescription.ByteWidth = static_cast<UINT>(sizeof(CameraConstants));
    cameraDescription.Usage = D3D11_USAGE_DYNAMIC;
    cameraDescription.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cameraDescription.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    const HRESULT cameraResult = device_->CreateBuffer(
        &cameraDescription, nullptr, cameraConstantBuffer_.GetAddressOf());
    if (FAILED(cameraResult)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateBuffer(camera constants)", cameraResult));
    }

    D3D11_BUFFER_DESC meshConstantDescription{};
    meshConstantDescription.ByteWidth = static_cast<UINT>(sizeof(MeshConstants));
    meshConstantDescription.Usage = D3D11_USAGE_DYNAMIC;
    meshConstantDescription.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    meshConstantDescription.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    const HRESULT meshConstantResult = device_->CreateBuffer(
        &meshConstantDescription, nullptr, meshConstantBuffer_.GetAddressOf());
    if (FAILED(meshConstantResult)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateBuffer(mesh constants)", meshConstantResult));
    }

    return RendererResult::success();
}

RendererResult D3D11Renderer::createShaderResources(const std::filesystem::path& shaderPath) {
    Microsoft::WRL::ComPtr<ID3DBlob> vertexBytecode;
    RendererResult result = compileShader(shaderPath, "VSMain", "vs_5_0", vertexBytecode);
    if (!result) {
        return result;
    }

    Microsoft::WRL::ComPtr<ID3DBlob> pixelBytecode;
    result = compileShader(shaderPath, "PSMain", "ps_5_0", pixelBytecode);
    if (!result) {
        return result;
    }

    HRESULT createResult = device_->CreateVertexShader(
        vertexBytecode->GetBufferPointer(),
        vertexBytecode->GetBufferSize(),
        nullptr,
        vertexShader_.GetAddressOf());
    if (FAILED(createResult)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateVertexShader(box)", createResult));
    }

    createResult = device_->CreatePixelShader(
        pixelBytecode->GetBufferPointer(),
        pixelBytecode->GetBufferSize(),
        nullptr,
        pixelShader_.GetAddressOf());
    if (FAILED(createResult)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreatePixelShader(box)", createResult));
    }

    const std::array<D3D11_INPUT_ELEMENT_DESC, 6> layout{{
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"WORLD", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, static_cast<UINT>(offsetof(InstanceData, world0)), D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"WORLD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, static_cast<UINT>(offsetof(InstanceData, world1)), D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"WORLD", 2, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, static_cast<UINT>(offsetof(InstanceData, world2)), D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"WORLD", 3, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, static_cast<UINT>(offsetof(InstanceData, world3)), D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, static_cast<UINT>(offsetof(InstanceData, color)), D3D11_INPUT_PER_INSTANCE_DATA, 1},
    }};

    createResult = device_->CreateInputLayout(
        layout.data(),
        static_cast<UINT>(layout.size()),
        vertexBytecode->GetBufferPointer(),
        vertexBytecode->GetBufferSize(),
        inputLayout_.GetAddressOf());
    if (FAILED(createResult)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateInputLayout(box)", createResult));
    }

    const std::filesystem::path meshShaderPath = shaderPath.parent_path() / "Mesh.hlsl";
    Microsoft::WRL::ComPtr<ID3DBlob> meshVertexBytecode;
    result = compileShader(meshShaderPath, "VSMain", "vs_5_0", meshVertexBytecode);
    if (!result) {
        return result;
    }

    Microsoft::WRL::ComPtr<ID3DBlob> meshPixelBytecode;
    result = compileShader(meshShaderPath, "PSMain", "ps_5_0", meshPixelBytecode);
    if (!result) {
        return result;
    }

    createResult = device_->CreateVertexShader(
        meshVertexBytecode->GetBufferPointer(),
        meshVertexBytecode->GetBufferSize(),
        nullptr,
        meshVertexShader_.GetAddressOf());
    if (FAILED(createResult)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateVertexShader(mesh)", createResult));
    }

    createResult = device_->CreatePixelShader(
        meshPixelBytecode->GetBufferPointer(),
        meshPixelBytecode->GetBufferSize(),
        nullptr,
        meshPixelShader_.GetAddressOf());
    if (FAILED(createResult)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreatePixelShader(mesh)", createResult));
    }

    const std::array<D3D11_INPUT_ELEMENT_DESC, 2> meshLayout{{
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, static_cast<UINT>(offsetof(MeshGpuVertex, position)), D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, static_cast<UINT>(offsetof(MeshGpuVertex, normal)), D3D11_INPUT_PER_VERTEX_DATA, 0},
    }};
    createResult = device_->CreateInputLayout(
        meshLayout.data(),
        static_cast<UINT>(meshLayout.size()),
        meshVertexBytecode->GetBufferPointer(),
        meshVertexBytecode->GetBufferSize(),
        meshInputLayout_.GetAddressOf());
    if (FAILED(createResult)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateInputLayout(mesh)", createResult));
    }

    return RendererResult::success();
}

RendererResult D3D11Renderer::createPipelineStates() {
    D3D11_RASTERIZER_DESC solidDescription{};
    solidDescription.FillMode = D3D11_FILL_SOLID;
    solidDescription.CullMode = D3D11_CULL_BACK;
    solidDescription.DepthClipEnable = TRUE;
    solidDescription.MultisampleEnable = TRUE;
    HRESULT result = device_->CreateRasterizerState(
        &solidDescription, solidRasterizer_.GetAddressOf());
    if (FAILED(result)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateRasterizerState(solid)", result));
    }

    D3D11_RASTERIZER_DESC wireDescription = solidDescription;
    wireDescription.FillMode = D3D11_FILL_WIREFRAME;
    wireDescription.CullMode = D3D11_CULL_NONE;
    result = device_->CreateRasterizerState(
        &wireDescription, wireframeRasterizer_.GetAddressOf());
    if (FAILED(result)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateRasterizerState(wireframe)", result));
    }

    D3D11_BLEND_DESC opaqueDescription{};
    opaqueDescription.RenderTarget[0].BlendEnable = FALSE;
    opaqueDescription.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    result = device_->CreateBlendState(&opaqueDescription, opaqueBlend_.GetAddressOf());
    if (FAILED(result)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateBlendState(opaque)", result));
    }

    D3D11_BLEND_DESC alphaDescription = opaqueDescription;
    alphaDescription.RenderTarget[0].BlendEnable = TRUE;
    alphaDescription.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    alphaDescription.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    alphaDescription.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    alphaDescription.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    alphaDescription.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    alphaDescription.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    result = device_->CreateBlendState(&alphaDescription, alphaBlend_.GetAddressOf());
    if (FAILED(result)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateBlendState(alpha)", result));
    }

    D3D11_DEPTH_STENCIL_DESC depthWriteDescription{};
    depthWriteDescription.DepthEnable = TRUE;
    depthWriteDescription.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    depthWriteDescription.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    result = device_->CreateDepthStencilState(
        &depthWriteDescription, depthWriteState_.GetAddressOf());
    if (FAILED(result)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateDepthStencilState(write)", result));
    }

    D3D11_DEPTH_STENCIL_DESC depthReadDescription = depthWriteDescription;
    depthReadDescription.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    result = device_->CreateDepthStencilState(
        &depthReadDescription, depthReadState_.GetAddressOf());
    if (FAILED(result)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateDepthStencilState(read)", result));
    }

    return RendererResult::success();
}

RendererResult D3D11Renderer::createShadowResources() {
    D3D11_TEXTURE2D_DESC textureDescription{};
    textureDescription.Width = kShadowMapSize;
    textureDescription.Height = kShadowMapSize;
    textureDescription.MipLevels = 1;
    textureDescription.ArraySize = 1;
    textureDescription.Format = DXGI_FORMAT_R32_TYPELESS;
    textureDescription.SampleDesc.Count = 1;
    textureDescription.Usage = D3D11_USAGE_DEFAULT;
    textureDescription.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    HRESULT result = device_->CreateTexture2D(
        &textureDescription, nullptr, texture.GetAddressOf());
    if (FAILED(result)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateTexture2D(shadow)", result));
    }

    D3D11_DEPTH_STENCIL_VIEW_DESC depthDescription{};
    depthDescription.Format = DXGI_FORMAT_D32_FLOAT;
    depthDescription.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    result = device_->CreateDepthStencilView(
        texture.Get(), &depthDescription, shadowDepthView_.GetAddressOf());
    if (FAILED(result)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateDepthStencilView(shadow)", result));
    }

    D3D11_SHADER_RESOURCE_VIEW_DESC viewDescription{};
    viewDescription.Format = DXGI_FORMAT_R32_FLOAT;
    viewDescription.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    viewDescription.Texture2D.MipLevels = 1;
    result = device_->CreateShaderResourceView(
        texture.Get(), &viewDescription, shadowView_.GetAddressOf());
    if (FAILED(result)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateShaderResourceView(shadow)", result));
    }

    D3D11_SAMPLER_DESC samplerDescription{};
    samplerDescription.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
    samplerDescription.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDescription.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDescription.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDescription.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
    samplerDescription.MaxLOD = D3D11_FLOAT32_MAX;
    result = device_->CreateSamplerState(&samplerDescription, shadowSampler_.GetAddressOf());
    if (FAILED(result)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateSamplerState(shadow)", result));
    }

    D3D11_RASTERIZER_DESC rasterizerDescription{};
    rasterizerDescription.FillMode = D3D11_FILL_SOLID;
    // Both sides cast, so thin and open meshes keep their shadows.
    rasterizerDescription.CullMode = D3D11_CULL_NONE;
    rasterizerDescription.SlopeScaledDepthBias = 1.5f;
    rasterizerDescription.DepthClipEnable = FALSE;
    result = device_->CreateRasterizerState(
        &rasterizerDescription, shadowRasterizer_.GetAddressOf());
    if (FAILED(result)) {
        return RendererResult::failure(hresultError("ID3D11Device::CreateRasterizerState(shadow)", result));
    }
    return RendererResult::success();
}

RendererResult D3D11Renderer::uploadCamera(
    const DirectX::XMMATRIX& viewProjection,
    const DirectX::XMMATRIX& lightViewProjection,
    const OrthoCamera& camera) {
    D3D11_MAPPED_SUBRESOURCE mapped{};
    const HRESULT mapResult = context_->Map(
        cameraConstantBuffer_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    if (FAILED(mapResult)) {
        return RendererResult::failure(hresultError("ID3D11DeviceContext::Map(camera)", mapResult));
    }
    auto* constants = static_cast<CameraConstants*>(mapped.pData);
    DirectX::XMStoreFloat4x4(&constants->viewProjection, viewProjection);
    DirectX::XMStoreFloat4x4(&constants->lightViewProjection, lightViewProjection);
    DirectX::XMStoreFloat4(&constants->toSun, sunDirection());
    const Vec3 eye = camera.worldPosition();
    const Vec3 target = camera.target();
    DirectX::XMStoreFloat4(&constants->toViewer, DirectX::XMVector3Normalize(
        DirectX::XMVectorSet(eye.x - target.x, eye.y - target.y, eye.z - target.z, 0.0f)));
    constants->shadowInfo = DirectX::XMFLOAT4(
        1.0f / static_cast<float>(kShadowMapSize), 1.0f, 0.0f, 0.0f);
    context_->Unmap(cameraConstantBuffer_.Get(), 0);
    return RendererResult::success();
}

RendererResult D3D11Renderer::renderShadowMap(
    const ComposedScene& scene,
    const OrthoCamera& camera,
    const DirectX::XMMATRIX& lightViewProjection) {
    ID3D11ShaderResourceView* none = nullptr;
    context_->PSSetShaderResources(0, 1, &none);
    context_->OMSetRenderTargets(0, nullptr, shadowDepthView_.Get());
    context_->ClearDepthStencilView(shadowDepthView_.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
    const D3D11_VIEWPORT shadowViewport{
        0.0f, 0.0f,
        static_cast<float>(kShadowMapSize), static_cast<float>(kShadowMapSize),
        0.0f, 1.0f};
    context_->RSSetViewports(1, &shadowViewport);

    RendererResult result = uploadCamera(lightViewProjection, lightViewProjection, camera);
    if (result) {
        shadowPass_ = true;
        result = drawBatch(scene.opaque, false, false);
        if (result) {
            result = drawMeshBatch(scene.opaqueMeshes, false, false);
        }
        shadowPass_ = false;
    }
    return result;
}

RendererResult D3D11Renderer::renderWorld(const ComposedScene& scene, const OrthoCamera& camera) {
    if (device_ == nullptr || context_ == nullptr || swapChain_ == nullptr) {
        return RendererResult::failure("renderWorld called before renderer initialization");
    }
    if (width_ == 0 || height_ == 0) {
        return RendererResult::success();
    }

    meshDrawCalls_ = 0;
    const DirectX::XMMATRIX lightViewProjection = lightMatrix(camera);
    RendererResult result = renderShadowMap(scene, camera, lightViewProjection);
    if (!result) {
        return result;
    }
    result = uploadCamera(camera.viewProjectionMatrix(), lightViewProjection, camera);
    if (!result) {
        return result;
    }

    constexpr float clearColor[4] = {0.44f, 0.60f, 0.38f, 1.0f};
    context_->ClearRenderTargetView(renderTargetView_.Get(), clearColor);
    context_->ClearDepthStencilView(
        depthStencilView_.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
    ID3D11RenderTargetView* renderTarget = renderTargetView_.Get();
    context_->OMSetRenderTargets(1, &renderTarget, depthStencilView_.Get());
    context_->RSSetViewports(1, &viewport_);
    ID3D11ShaderResourceView* shadow = shadowView_.Get();
    context_->PSSetShaderResources(0, 1, &shadow);
    ID3D11SamplerState* sampler = shadowSampler_.Get();
    context_->PSSetSamplers(0, 1, &sampler);

    result = drawBatch(scene.opaque, false, false);
    if (result) result = drawMeshBatch(scene.opaqueMeshes, false, false);
    if (result) result = drawBatch(scene.translucent, false, true);
    if (result) result = drawMeshBatch(scene.translucentMeshes, false, true);
    if (result) result = drawBatch(scene.wireframe, true, true);
    if (result) result = drawMeshBatch(scene.wireframeMeshes, true, true);
    if (!result) {
        return result;
    }

    if (sampledColor_) {
        context_->ResolveSubresource(
            backBuffer_.Get(), 0, sampledColor_.Get(), 0, DXGI_FORMAT_R8G8B8A8_UNORM);
    }
    return RendererResult::success();
}

RendererResult D3D11Renderer::drawBatch(
    const std::vector<ComposedBox>& boxes,
    bool wireframe,
    bool alphaBlend) {
    if (boxes.empty()) {
        return RendererResult::success();
    }

    context_->RSSetState(shadowPass_ ? shadowRasterizer_.Get()
                         : wireframe ? wireframeRasterizer_.Get()
                                     : solidRasterizer_.Get());
    context_->OMSetBlendState(
        alphaBlend ? alphaBlend_.Get() : opaqueBlend_.Get(), nullptr, 0xFFFFFFFFu);
    context_->OMSetDepthStencilState(
        alphaBlend ? depthReadState_.Get() : depthWriteState_.Get(), 0);
    context_->IASetInputLayout(inputLayout_.Get());
    context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context_->IASetIndexBuffer(cubeIndexBuffer_.Get(), DXGI_FORMAT_R16_UINT, 0);
    context_->VSSetShader(vertexShader_.Get(), nullptr, 0);
    context_->PSSetShader(shadowPass_ ? nullptr : pixelShader_.Get(), nullptr, 0);
    ID3D11Buffer* cameraBuffer = cameraConstantBuffer_.Get();
    context_->VSSetConstantBuffers(0, 1, &cameraBuffer);
    context_->PSSetConstantBuffers(0, 1, &cameraBuffer);

    ID3D11Buffer* vertexBuffers[] = {cubeVertexBuffer_.Get(), instanceBuffer_.Get()};
    const UINT strides[] = {
        static_cast<UINT>(sizeof(Vertex)),
        static_cast<UINT>(sizeof(InstanceData)),
    };
    const UINT offsets[] = {0, 0};
    context_->IASetVertexBuffers(0, 2, vertexBuffers, strides, offsets);

    std::size_t batchOffset = 0;
    while (batchOffset < boxes.size()) {
        const std::size_t count = std::min(kMaxInstancesPerDraw, boxes.size() - batchOffset);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        const HRESULT mapResult = context_->Map(
            instanceBuffer_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
        if (FAILED(mapResult)) {
            return RendererResult::failure(hresultError("ID3D11DeviceContext::Map(instance)", mapResult));
        }

        auto* destination = static_cast<InstanceData*>(mapped.pData);
        for (std::size_t index = 0; index < count; ++index) {
            const ComposedBox& box = boxes[batchOffset + index];
            float sizeY = box.item.size.y;
            float centerY = box.item.center.y;
            if (box.cutaway) {
                const float baseY = centerY - sizeY * 0.5f;
                sizeY *= kCutawayHeightFactor;
                centerY = baseY + sizeY * 0.5f;
            }

            const DirectX::XMMATRIX world = DirectX::XMMatrixMultiply(
                DirectX::XMMatrixScaling(box.item.size.x, sizeY, box.item.size.z),
                DirectX::XMMatrixTranslation(box.item.center.x, centerY, box.item.center.z));
            DirectX::XMFLOAT4X4 matrix{};
            DirectX::XMStoreFloat4x4(&matrix, world);

            destination[index].world0 = DirectX::XMFLOAT4(matrix._11, matrix._12, matrix._13, matrix._14);
            destination[index].world1 = DirectX::XMFLOAT4(matrix._21, matrix._22, matrix._23, matrix._24);
            destination[index].world2 = DirectX::XMFLOAT4(matrix._31, matrix._32, matrix._33, matrix._34);
            destination[index].world3 = DirectX::XMFLOAT4(matrix._41, matrix._42, matrix._43, matrix._44);
            destination[index].color = DirectX::XMFLOAT4(
                box.item.color.r,
                box.item.color.g,
                box.item.color.b,
                box.item.color.a);
        }

        context_->Unmap(instanceBuffer_.Get(), 0);
        context_->DrawIndexedInstanced(
            kCubeIndexCount,
            static_cast<UINT>(count),
            0,
            0,
            0);
        batchOffset += count;
    }

    return RendererResult::success();
}

RendererResult D3D11Renderer::ensureMeshCached(
    AssetHandle handle,
    const GpuMesh*& output) {
    const auto cached = meshCache_.find(handle.value);
    if (cached != meshCache_.end()) {
        output = &cached->second;
        return RendererResult::success();
    }
    if (assetRegistry_ == nullptr) {
        return RendererResult::failure("mesh draw requested without a runtime asset registry");
    }

    const RuntimeAsset* asset = nullptr;
    try {
        asset = &assetRegistry_->asset(handle);
    } catch (const std::exception& exception) {
        return RendererResult::failure(std::string("runtime mesh lookup failed: ") + exception.what());
    }

    GpuMesh staged;
    staged.primitives.reserve(asset->mesh.primitives.size());
    for (const MeshPrimitive& primitive : asset->mesh.primitives) {
        if (primitive.vertices.empty() || primitive.indices.empty()) {
            return RendererResult::failure("runtime mesh contains an empty primitive");
        }
        const std::size_t vertexBytes = primitive.vertices.size() * sizeof(MeshGpuVertex);
        const std::size_t indexBytes = primitive.indices.size() * sizeof(std::uint32_t);
        if (vertexBytes > static_cast<std::size_t>(std::numeric_limits<UINT>::max()) ||
            indexBytes > static_cast<std::size_t>(std::numeric_limits<UINT>::max()) ||
            primitive.indices.size() > static_cast<std::size_t>(std::numeric_limits<UINT>::max())) {
            return RendererResult::failure("runtime mesh primitive exceeds D3D11 buffer limits");
        }

        std::vector<MeshGpuVertex> vertices;
        vertices.reserve(primitive.vertices.size());
        for (const MeshVertex& vertex : primitive.vertices) {
            vertices.push_back(MeshGpuVertex{
                DirectX::XMFLOAT3(vertex.position.x, vertex.position.y, vertex.position.z),
                DirectX::XMFLOAT3(vertex.normal.x, vertex.normal.y, vertex.normal.z),
            });
        }

        GpuPrimitive gpuPrimitive;
        D3D11_BUFFER_DESC vertexDescription{};
        vertexDescription.ByteWidth = static_cast<UINT>(vertexBytes);
        vertexDescription.Usage = D3D11_USAGE_IMMUTABLE;
        vertexDescription.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA vertexData{};
        vertexData.pSysMem = vertices.data();
        const HRESULT vertexResult = device_->CreateBuffer(
            &vertexDescription, &vertexData, gpuPrimitive.vertexBuffer.GetAddressOf());
        if (FAILED(vertexResult)) {
            return RendererResult::failure(hresultError("ID3D11Device::CreateBuffer(mesh vertex)", vertexResult));
        }

        D3D11_BUFFER_DESC indexDescription{};
        indexDescription.ByteWidth = static_cast<UINT>(indexBytes);
        indexDescription.Usage = D3D11_USAGE_IMMUTABLE;
        indexDescription.BindFlags = D3D11_BIND_INDEX_BUFFER;
        D3D11_SUBRESOURCE_DATA indexData{};
        indexData.pSysMem = primitive.indices.data();
        const HRESULT indexResult = device_->CreateBuffer(
            &indexDescription, &indexData, gpuPrimitive.indexBuffer.GetAddressOf());
        if (FAILED(indexResult)) {
            return RendererResult::failure(hresultError("ID3D11Device::CreateBuffer(mesh index)", indexResult));
        }

        gpuPrimitive.indexCount = static_cast<UINT>(primitive.indices.size());
        gpuPrimitive.materialIndex = primitive.materialIndex;
        staged.primitives.push_back(std::move(gpuPrimitive));
    }

    const auto [inserted, didInsert] = meshCache_.emplace(handle.value, std::move(staged));
    static_cast<void>(didInsert);
    output = &inserted->second;
    return RendererResult::success();
}

RendererResult D3D11Renderer::drawMeshBatch(
    const std::vector<ComposedMesh>& meshes,
    bool wireframe,
    bool alphaBlend) {
    if (meshes.empty()) {
        return RendererResult::success();
    }
    if (assetRegistry_ == nullptr) {
        return RendererResult::failure("mesh draw requested without a runtime asset registry");
    }

    context_->RSSetState(shadowPass_ ? shadowRasterizer_.Get()
                         : wireframe ? wireframeRasterizer_.Get()
                                     : solidRasterizer_.Get());
    context_->OMSetBlendState(
        alphaBlend ? alphaBlend_.Get() : opaqueBlend_.Get(), nullptr, 0xFFFFFFFFu);
    context_->OMSetDepthStencilState(
        alphaBlend ? depthReadState_.Get() : depthWriteState_.Get(), 0);
    context_->IASetInputLayout(meshInputLayout_.Get());
    context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context_->VSSetShader(meshVertexShader_.Get(), nullptr, 0);
    context_->PSSetShader(shadowPass_ ? nullptr : meshPixelShader_.Get(), nullptr, 0);
    ID3D11Buffer* cameraBuffer = cameraConstantBuffer_.Get();
    context_->VSSetConstantBuffers(0, 1, &cameraBuffer);
    context_->PSSetConstantBuffers(0, 1, &cameraBuffer);
    ID3D11Buffer* meshBuffer = meshConstantBuffer_.Get();
    context_->VSSetConstantBuffers(1, 1, &meshBuffer);

    for (const ComposedMesh& composed : meshes) {
        const GpuMesh* gpuMesh = nullptr;
        RendererResult cacheResult = ensureMeshCached(composed.item.asset, gpuMesh);
        if (!cacheResult) {
            return cacheResult;
        }

        const RuntimeAsset* runtimeAsset = nullptr;
        try {
            runtimeAsset = &assetRegistry_->asset(composed.item.asset);
        } catch (const std::exception& exception) {
            return RendererResult::failure(std::string("runtime mesh lookup failed: ") + exception.what());
        }

        float scaleY = composed.item.transform.scale.y;
        float translationY = composed.item.transform.translation.y;
        if (composed.cutaway) {
            const float localBase = runtimeAsset->mesh.bounds.min.y;
            const float worldBase = translationY + localBase * scaleY;
            scaleY *= kCutawayHeightFactor;
            translationY = worldBase - localBase * scaleY;
        }

        const DirectX::XMMATRIX world =
            DirectX::XMMatrixScaling(
                composed.item.transform.scale.x,
                scaleY,
                composed.item.transform.scale.z) *
            DirectX::XMMatrixRotationY(composed.item.transform.yawRadians) *
            DirectX::XMMatrixTranslation(
                composed.item.transform.translation.x,
                translationY,
                composed.item.transform.translation.z);
        const DirectX::XMMATRIX normalWorld =
            DirectX::XMMatrixTranspose(DirectX::XMMatrixInverse(nullptr, world));

        for (const GpuPrimitive& primitive : gpuMesh->primitives) {
            MeshMaterial material;
            if (primitive.materialIndex < runtimeAsset->mesh.materials.size()) {
                material = runtimeAsset->mesh.materials[primitive.materialIndex];
            }

            D3D11_MAPPED_SUBRESOURCE mapped{};
            const HRESULT mapResult = context_->Map(
                meshConstantBuffer_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
            if (FAILED(mapResult)) {
                return RendererResult::failure(hresultError("ID3D11DeviceContext::Map(mesh constants)", mapResult));
            }

            auto* constants = static_cast<MeshConstants*>(mapped.pData);
            DirectX::XMStoreFloat4x4(&constants->world, world);
            DirectX::XMStoreFloat4x4(&constants->normalWorld, normalWorld);
            constants->color = DirectX::XMFLOAT4(
                material.baseColor.r * composed.item.tint.r,
                material.baseColor.g * composed.item.tint.g,
                material.baseColor.b * composed.item.tint.b,
                material.baseColor.a * composed.item.tint.a);
            context_->Unmap(meshConstantBuffer_.Get(), 0);

            ID3D11Buffer* vertexBuffer = primitive.vertexBuffer.Get();
            const UINT stride = static_cast<UINT>(sizeof(MeshGpuVertex));
            const UINT offset = 0;
            context_->IASetVertexBuffers(0, 1, &vertexBuffer, &stride, &offset);
            context_->IASetIndexBuffer(primitive.indexBuffer.Get(), DXGI_FORMAT_R32_UINT, 0);
            context_->DrawIndexed(primitive.indexCount, 0, 0);
            if (!shadowPass_)
                ++meshDrawCalls_;
        }
    }

    return RendererResult::success();
}

RendererResult D3D11Renderer::render(const ComposedScene& scene, const OrthoCamera& camera) {
    RendererResult result = renderWorld(scene, camera);
    return result ? present() : result;
}

void D3D11Renderer::setAssetRegistry(const RuntimeAssetRegistry* registry) noexcept {
    if (assetRegistry_ != registry) {
        meshCache_.clear();
    }
    assetRegistry_ = registry;
}

RendererStats D3D11Renderer::stats() const noexcept {
    return RendererStats{meshCache_.size(), meshDrawCalls_};
}

void D3D11Renderer::shutdown() noexcept {
    if (context_ != nullptr) {
        context_->ClearState();
        context_->Flush();
    }

    meshCache_.clear();
    assetRegistry_ = nullptr;
    meshDrawCalls_ = 0;
    shadowDepthView_.Reset();
    shadowView_.Reset();
    shadowSampler_.Reset();
    shadowRasterizer_.Reset();
    depthReadState_.Reset();
    depthWriteState_.Reset();
    alphaBlend_.Reset();
    opaqueBlend_.Reset();
    wireframeRasterizer_.Reset();
    solidRasterizer_.Reset();
    meshInputLayout_.Reset();
    meshPixelShader_.Reset();
    meshVertexShader_.Reset();
    inputLayout_.Reset();
    pixelShader_.Reset();
    vertexShader_.Reset();
    meshConstantBuffer_.Reset();
    cameraConstantBuffer_.Reset();
    instanceBuffer_.Reset();
    cubeIndexBuffer_.Reset();
    cubeVertexBuffer_.Reset();
    depthStencilView_.Reset();
    depthTexture_.Reset();
    renderTargetView_.Reset();
    sampledColor_.Reset();
    backBuffer_.Reset();
    swapChain_.Reset();
    context_.Reset();
    device_.Reset();
    width_ = 0;
    height_ = 0;
    viewport_ = {};
}

}  // namespace hh::renderer

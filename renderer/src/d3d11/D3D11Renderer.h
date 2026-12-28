#pragma once

#include <d3d11.h>
#include <wrl/client.h>
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "hh/renderer/Camera.h"
#include "hh/renderer/RenderScene.h"
#include "hh/renderer/RuntimeAssetRegistry.h"

namespace hh::renderer {

struct RendererResult {
    bool succeeded{true};
    std::string error;

    [[nodiscard]] explicit operator bool() const noexcept { return succeeded; }
    [[nodiscard]] static RendererResult success() { return {}; }
    [[nodiscard]] static RendererResult failure(std::string message) {
        return RendererResult{false, std::move(message)};
    }
};

struct RendererStats {
    std::size_t cachedMeshes{};
    std::uint64_t meshDrawCalls{};
};

class D3D11Renderer {
public:
    D3D11Renderer() = default;
    ~D3D11Renderer();

    D3D11Renderer(const D3D11Renderer&) = delete;
    D3D11Renderer& operator=(const D3D11Renderer&) = delete;

    [[nodiscard]] RendererResult initialize(
        HWND window,
        std::uint32_t width,
        std::uint32_t height,
        const std::filesystem::path& shaderPath,
        bool softwareDevice = false);
    [[nodiscard]] RendererResult resize(std::uint32_t width, std::uint32_t height);
    [[nodiscard]] RendererResult render(const ComposedScene& scene, const OrthoCamera& camera);
    [[nodiscard]] RendererResult renderWorld(const ComposedScene& scene, const OrthoCamera& camera);
    [[nodiscard]] RendererResult present();

    [[nodiscard]] ID3D11Device* device() const noexcept { return device_.Get(); }
    [[nodiscard]] IDXGISwapChain* swapChain() const noexcept { return swapChain_.Get(); }

    // The registry is owned by the caller and must outlive rendering. Changing
    // registries invalidates the device-local mesh cache.
    void setAssetRegistry(const RuntimeAssetRegistry* registry) noexcept;
    [[nodiscard]] RendererStats stats() const noexcept;

    void shutdown() noexcept;

private:
    struct Vertex;
    struct InstanceData;
    struct CameraConstants;
    struct MeshGpuVertex;
    struct MeshConstants;

    struct GpuPrimitive {
        Microsoft::WRL::ComPtr<ID3D11Buffer> vertexBuffer;
        Microsoft::WRL::ComPtr<ID3D11Buffer> indexBuffer;
        UINT indexCount{};
        std::size_t materialIndex{};
    };

    struct GpuMesh {
        std::vector<GpuPrimitive> primitives;
    };

    [[nodiscard]] RendererResult createSizeDependentResources(std::uint32_t width, std::uint32_t height);
    [[nodiscard]] RendererResult createGeometryResources();
    [[nodiscard]] RendererResult createShaderResources(const std::filesystem::path& shaderPath);
    [[nodiscard]] RendererResult createPipelineStates();
    [[nodiscard]] RendererResult createShadowResources();
    [[nodiscard]] RendererResult uploadCamera(
        const DirectX::XMMATRIX& viewProjection,
        const DirectX::XMMATRIX& lightViewProjection,
        const OrthoCamera& camera);
    [[nodiscard]] RendererResult renderShadowMap(
        const ComposedScene& scene,
        const OrthoCamera& camera,
        const DirectX::XMMATRIX& lightViewProjection);
    [[nodiscard]] RendererResult drawBatch(
        const std::vector<ComposedBox>& boxes,
        bool wireframe,
        bool alphaBlend);
    [[nodiscard]] RendererResult drawMeshBatch(
        const std::vector<ComposedMesh>& meshes,
        bool wireframe,
        bool alphaBlend);
    [[nodiscard]] RendererResult ensureMeshCached(
        AssetHandle handle,
        const GpuMesh*& output);

    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context_;
    Microsoft::WRL::ComPtr<IDXGISwapChain> swapChain_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> backBuffer_;
    // Multisampled colour target; null when the device only offers one sample.
    Microsoft::WRL::ComPtr<ID3D11Texture2D> sampledColor_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> renderTargetView_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> depthTexture_;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilView> depthStencilView_;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilView> shadowDepthView_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> shadowView_;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> shadowSampler_;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> shadowRasterizer_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> cubeVertexBuffer_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> cubeIndexBuffer_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> instanceBuffer_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> cameraConstantBuffer_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> meshConstantBuffer_;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> vertexShader_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> pixelShader_;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> inputLayout_;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> meshVertexShader_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> meshPixelShader_;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> meshInputLayout_;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> solidRasterizer_;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> wireframeRasterizer_;
    Microsoft::WRL::ComPtr<ID3D11BlendState> opaqueBlend_;
    Microsoft::WRL::ComPtr<ID3D11BlendState> alphaBlend_;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> depthWriteState_;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> depthReadState_;
    std::unordered_map<std::uint32_t, GpuMesh> meshCache_;
    const RuntimeAssetRegistry* assetRegistry_{};
    std::uint64_t meshDrawCalls_{};
    bool shadowPass_{};
    D3D11_VIEWPORT viewport_{};
    std::uint32_t width_{};
    std::uint32_t height_{};
};

}  // namespace hh::renderer

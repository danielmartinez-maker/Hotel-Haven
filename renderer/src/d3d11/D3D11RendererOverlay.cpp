#include "d3d11/D3D11Renderer.h"

#include <sstream>
#include <string_view>

namespace hh::renderer {
namespace {

std::string overlayHresultError(std::string_view operation, HRESULT result) {
    std::ostringstream stream;
    stream << operation << " failed (HRESULT 0x" << std::hex << std::uppercase
           << static_cast<unsigned long>(result) << ')';
    return stream.str();
}

}  // namespace

RendererResult D3D11Renderer::present() {
    if (device_ == nullptr || swapChain_ == nullptr) {
        return RendererResult::failure("present called before renderer initialization");
    }
    if (width_ == 0 || height_ == 0) {
        return RendererResult::success();
    }

    const HRESULT presentResult = swapChain_->Present(1, 0);
    if (presentResult == DXGI_ERROR_DEVICE_REMOVED || presentResult == DXGI_ERROR_DEVICE_RESET) {
        const HRESULT reason = device_->GetDeviceRemovedReason();
        return RendererResult::failure(
            overlayHresultError("IDXGISwapChain::Present(device lost)", reason));
    }
    if (FAILED(presentResult)) {
        return RendererResult::failure(overlayHresultError("IDXGISwapChain::Present", presentResult));
    }
    return RendererResult::success();
}

}  // namespace hh::renderer

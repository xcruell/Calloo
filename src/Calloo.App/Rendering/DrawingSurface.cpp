#include "pch.h"
#include "Rendering/DrawingSurface.h"

namespace calloo
{

namespace
{

constexpr UINT BufferCount = 2;
constexpr UINT TargetFlags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
constexpr DXGI_FORMAT PixelFormat = DXGI_FORMAT_B8G8R8A8_UNORM;
// Of a letter, in relation to its height.
constexpr float LetterWidth = 0.5f;

bool IsDeviceLost(HRESULT result) noexcept
{
    return result == DXGI_ERROR_DEVICE_REMOVED || result == DXGI_ERROR_DEVICE_RESET ||
           result == D2DERR_RECREATE_TARGET;
}

} // namespace

D2D1_COLOR_F ToFloat(slipway::ColorValue color) noexcept
{
    return {color.red / 255.0f, color.green / 255.0f, color.blue / 255.0f, color.alpha / 255.0f};
}

slipway::ColorValue TextOn(slipway::ColorValue fill) noexcept
{
    constexpr slipway::ColorValue Black{255, 0, 0, 0};
    constexpr slipway::ColorValue White{255, 255, 255, 255};
    return slipway::Contrast(fill, Black) > slipway::Contrast(fill, White) ? Black : White;
}

DrawingSurface::DrawingSurface(std::function<void(IDXGISwapChain1*)> show) : m_show{std::move(show)}
{
    CreateDevice();
}

void DrawingSurface::CreateDevice()
{
    m_context = nullptr;
    m_brush = nullptr;
    ++m_generation;
    m_swapChain = nullptr;
    m_isReady.reset();
    m_device = nullptr;
    const auto create = [this](D3D_DRIVER_TYPE type) {
        return D3D11CreateDevice(nullptr, type, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0,
                                 D3D11_SDK_VERSION, m_device.put(), nullptr, nullptr);
    };
    // Without a graphics card, for example in a virtual machine, Windows draws by itself.
    if (create(D3D_DRIVER_TYPE_HARDWARE) == DXGI_ERROR_UNSUPPORTED)
    {
        winrt::check_hresult(create(D3D_DRIVER_TYPE_WARP));
    }
    winrt::check_bool(m_device != nullptr);

    winrt::com_ptr<ID2D1Factory1> factory;
    winrt::check_hresult(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, factory.put()));
    winrt::com_ptr<ID2D1Device> device;
    winrt::check_hresult(factory->CreateDevice(m_device.as<IDXGIDevice>().get(), device.put()));
    winrt::check_hresult(device->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, m_context.put()));
    winrt::check_hresult(m_context->CreateSolidColorBrush(D2D1_COLOR_F{}, m_brush.put()));

    winrt::check_hresult(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                             reinterpret_cast<IUnknown**>(m_write.put())));
    winrt::check_hresult(m_write->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                                                   DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                                   TextSize, L"", m_text.put()));
    winrt::check_hresult(m_text->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER));
    winrt::check_hresult(m_text->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_FAR));
    winrt::check_hresult(m_text->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP));
}

void DrawingSurface::Resize(float width, float height, float scale)
{
    if (width == m_width && height == m_height && scale == m_scale)
    {
        return;
    }
    m_width = width;
    m_height = height;
    m_scale = scale;
    if (width > 0 && height > 0)
    {
        CreateTarget();
    }
}

HANDLE DrawingSurface::IsReady() const noexcept
{
    return m_isReady.get();
}

void DrawingSurface::CreateTarget()
{
    const UINT width = std::max(static_cast<UINT>(std::lround(m_width * m_scale)), 1u);
    const UINT height = std::max(static_cast<UINT>(std::lround(m_height * m_scale)), 1u);
    m_context->SetTarget(nullptr);
    if (m_swapChain)
    {
        winrt::check_hresult(
            m_swapChain->ResizeBuffers(BufferCount, width, height, PixelFormat, TargetFlags));
    }
    else
    {
        const DXGI_SWAP_CHAIN_DESC1 description{.Width = width,
                                                .Height = height,
                                                .Format = PixelFormat,
                                                .SampleDesc = {1, 0},
                                                .BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT,
                                                .BufferCount = BufferCount,
                                                .Scaling = DXGI_SCALING_STRETCH,
                                                .SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL,
                                                .AlphaMode = DXGI_ALPHA_MODE_IGNORE,
                                                .Flags = TargetFlags};
        const auto device = m_device.as<IDXGIDevice>();
        winrt::com_ptr<IDXGIAdapter> adapter;
        winrt::check_hresult(device->GetAdapter(adapter.put()));
        winrt::com_ptr<IDXGIFactory2> factory;
        winrt::check_hresult(adapter->GetParent(IID_PPV_ARGS(factory.put())));
        winrt::check_hresult(
            factory->CreateSwapChainForComposition(m_device.get(), &description, nullptr, m_swapChain.put()));
        const auto pictures = m_swapChain.as<IDXGISwapChain2>();
        // The picture is only right for the moment for which it was drawn.
        winrt::check_hresult(pictures->SetMaximumFrameLatency(1));
        m_isReady.reset(pictures->GetFrameLatencyWaitableObject());
        winrt::check_bool(static_cast<bool>(m_isReady));
        m_show(m_swapChain.get());
    }
    // Shows each drawn pixel as exactly one on the screen.
    const DXGI_MATRIX_3X2_F shrink{._11 = 1 / m_scale, ._22 = 1 / m_scale};
    winrt::check_hresult(m_swapChain.as<IDXGISwapChain2>()->SetMatrixTransform(&shrink));

    winrt::com_ptr<IDXGISurface> surface;
    winrt::check_hresult(m_swapChain->GetBuffer(0, IID_PPV_ARGS(surface.put())));
    const float dpi = 96 * m_scale;
    const D2D1_BITMAP_PROPERTIES1 properties{.pixelFormat = {PixelFormat, D2D1_ALPHA_MODE_IGNORE},
                                             .dpiX = dpi,
                                             .dpiY = dpi,
                                             .bitmapOptions = D2D1_BITMAP_OPTIONS_TARGET |
                                                              D2D1_BITMAP_OPTIONS_CANNOT_DRAW};
    winrt::com_ptr<ID2D1Bitmap1> target;
    winrt::check_hresult(m_context->CreateBitmapFromDxgiSurface(surface.get(), &properties, target.put()));
    m_context->SetTarget(target.get());
    m_context->SetDpi(dpi, dpi);
}

void DrawingSurface::Draw(slipway::ColorValue background, const std::function<void()>& draw)
{
    if (!m_swapChain)
    {
        return;
    }
    m_context->BeginDraw();
    m_context->Clear(ToFloat(background));
    draw();
    HRESULT result = m_context->EndDraw();
    if (SUCCEEDED(result))
    {
        result = m_swapChain->Present(1, 0);
    }
    if (IsDeviceLost(result))
    {
        CreateDevice();
        CreateTarget();
        return;
    }
    winrt::check_hresult(result);
}

float DrawingSurface::Width() const noexcept
{
    return m_width;
}

float DrawingSurface::Height() const noexcept
{
    return m_height;
}

float DrawingSurface::ToPixel(float place) const noexcept
{
    return std::round(place * m_scale) / m_scale;
}

ID2D1DeviceContext& DrawingSurface::Context() const noexcept
{
    return *m_context;
}

int DrawingSurface::Generation() const noexcept
{
    return m_generation;
}

void DrawingSurface::Outline(const D2D1_RECT_F& area, float radius, float width, slipway::ColorValue color)
{
    m_brush->SetColor(ToFloat(color));
    m_context->DrawRoundedRectangle(D2D1_ROUNDED_RECT{area, radius, radius}, m_brush.get(), width);
}

void DrawingSurface::Write(std::wstring_view text, const D2D1_RECT_F& area, slipway::ColorValue color)
{
    if (area.right - area.left < static_cast<float>(text.size()) * TextSize * LetterWidth)
    {
        return;
    }
    m_brush->SetColor(ToFloat(color));
    auto line = m_lines.find(text);
    if (line == m_lines.end())
    {
        winrt::com_ptr<IDWriteTextLayout> layout;
        winrt::check_hresult(m_write->CreateTextLayout(text.data(), static_cast<UINT32>(text.size()),
                                                       m_text.get(), 0, 0, layout.put()));
        line = m_lines.emplace(text, std::move(layout)).first;
    }
    // Without a size of its own, the text is centered above this point.
    m_context->DrawTextLayout({(area.left + area.right) / 2, area.bottom}, line->second.get(), m_brush.get());
}

void DrawingSurface::Fill(const D2D1_RECT_F& area, float radius, slipway::ColorValue color)
{
    m_brush->SetColor(ToFloat(color));
    if (radius == 0)
    {
        m_context->FillRectangle(area, m_brush.get());
        return;
    }
    m_context->FillRoundedRectangle(D2D1_ROUNDED_RECT{area, radius, radius}, m_brush.get());
}

} // namespace calloo

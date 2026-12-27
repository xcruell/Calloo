#pragma once

#include <functional>
#include <map>

#include <d2d1_1.h>
#include <d3d11.h>
#include <dwrite.h>
#include <dxgi1_3.h>

#include "Slipway.Core/Themes/ColorStyles.h"

namespace calloo
{

[[nodiscard]] D2D1_COLOR_F ToFloat(slipway::ColorValue color) noexcept;
// Black or white, whichever is easier to read. One of them always has a contrast of more than 4.5.
[[nodiscard]] slipway::ColorValue TextOn(slipway::ColorValue fill) noexcept;

// The pictures of a SwapChainPanel, and what all of them are made of. Belongs to the UI thread.
class DrawingSurface
{
public:
    static constexpr float TextSize = 10;

    // show takes the pictures. It is called again with other ones after the graphics card was lost.
    explicit DrawingSurface(std::function<void(IDXGISwapChain1*)> show);

    void Resize(float width, float height, float scale);
    // Signaled when the screen takes another picture. Each wait for it has to end in one Draw.
    // Empty before the first Resize.
    [[nodiscard]] HANDLE IsReady() const noexcept;
    // Shows what draw draws. Does nothing before the first Resize.
    void Draw(slipway::ColorValue background, const std::function<void()>& draw);

    [[nodiscard]] float Width() const noexcept;
    [[nodiscard]] float Height() const noexcept;
    // Where a thin line is sharp.
    [[nodiscard]] float ToPixel(float place) const noexcept;
    // While something is drawn.
    [[nodiscard]] ID2D1DeviceContext& Context() const noexcept;
    // Another number means that everything that was made with the context is useless.
    [[nodiscard]] int Generation() const noexcept;
    void Fill(const D2D1_RECT_F& area, float radius, slipway::ColorValue color);
    void Outline(const D2D1_RECT_F& area, float radius, float width, slipway::ColorValue color);
    // Centered, at the bottom of the area. Not at all if it is too narrow.
    void Write(std::wstring_view text, const D2D1_RECT_F& area, slipway::ColorValue color);

private:
    void CreateDevice();
    void CreateTarget();

    std::function<void(IDXGISwapChain1*)> m_show;
    winrt::com_ptr<ID3D11Device> m_device;
    winrt::com_ptr<ID2D1DeviceContext> m_context;
    winrt::com_ptr<IDXGISwapChain1> m_swapChain;
    wil::unique_handle m_isReady;
    winrt::com_ptr<ID2D1SolidColorBrush> m_brush;
    winrt::com_ptr<IDWriteFactory> m_write;
    winrt::com_ptr<IDWriteTextFormat> m_text;
    // The few texts there are. Arranging them anew in every picture takes longer than all the rest.
    std::map<std::wstring, winrt::com_ptr<IDWriteTextLayout>, std::less<>> m_lines;
    int m_generation{};
    float m_width{};
    float m_height{};
    float m_scale{1};
};

} // namespace calloo

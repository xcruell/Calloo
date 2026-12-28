#pragma once

#include "App.xaml.g.h"

#include "Composition/Services.h"
#include "Slipway.Core/Platform/SingleInstance.h"
#include "Views/MainWindow.xaml.h"

namespace winrt::Calloo::implementation
{

struct App : AppT<App>
{
    App();

    void OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&);

private:
    void OpenWindow(std::optional<MainWindow::Takeover> takeover);
    void ChangeLanguage();
    // Another start has handed over its files.
    void Receive(std::vector<std::wstring> files);

    // Empty while this version installs itself.
    std::optional<slipway::SingleInstance> m_instance;
    // Outlives the window.
    std::unique_ptr<calloo::Services> m_services;
    com_ptr<MainWindow> m_window;
};

} // namespace winrt::Calloo::implementation

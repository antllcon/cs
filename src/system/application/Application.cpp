#include "Application.h"
#include "src/core/types/event/EventHandling.h"
#include "src/system/AppConfig.h"
#include <chrono>
#include <filesystem>
#include <stdexcept>

namespace
{
void AssertIsWindowValid(const IWindow* window)
{
	if (!window)
	{
		throw std::runtime_error("Окно не передано в приложение");
	}

	if (!window->IsOpen())
	{
		throw std::runtime_error("Окно не инициализировано для применения системных настроек");
	}
}

void SetupWindowProperties(IWindow& window)
{
	window.SetTitleBarTheme(true);
	window.SetVSync(true);
	// window.SetIconColor(AppConfig::ICON_COLOR_LIGHT);
	window.SetIconFromFile("static/icon.png");
}
} // namespace

Application::Application(
	std::unique_ptr<IWindow> window,
	std::unique_ptr<IRenderer> renderer,
	std::unique_ptr<IAudioManager> audioManager)
	: m_window(std::move(window))
	, m_renderer(std::move(renderer))
	, m_audioManager(std::move(audioManager))
{
	AssertIsWindowValid(m_window.get());
	SetupWindowProperties(*m_window);
}

void Application::Init() const
{
	m_renderer->LoadFont(AppConfig::FONT_PATH, AppConfig::FONT_SIZE);
}

void Application::Run() const
{
	auto lastTime = std::chrono::steady_clock::now();

	while (m_window->IsOpen())
	{
		auto currentTime = std::chrono::steady_clock::now();
		std::chrono::duration<float> dt = currentTime - lastTime;
		lastTime = currentTime;

		ProcessEvents();
		UpdateLogic(dt.count());
		Render();
	}
}

void Application::Update() const
{
	if (m_window)
	{
		m_window->SetTitleBarTheme(true);
		m_window->SetIconColor(AppConfig::ICON_COLOR_LIGHT);
	}
}

void Application::ProcessEvents() const
{
	while (std::optional<Event> eventOpt = m_window->PollEvent())
	{
		const Event& event = eventOpt.value();

		std::visit(Overload{
					   [this](const WindowClosedEvent&) {
						   m_window->Close();
					   },
					   [](const auto&) {
					   }},
			event);
	}
}

void Application::UpdateLogic(float) const
{
}

void Application::Render() const
{
	m_renderer->Clear(AppConfig::DarkTheme::WINDOW_BG);
	m_renderer->Display();
}
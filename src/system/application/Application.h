#pragma once
#include "src/core/interfaces/IAudioManager.h"
#include "src/core/interfaces/IRenderer.h"
#include "src/core/interfaces/IWindow.h"
#include "src/system/Observer.h"

#include <memory>

class Application final : public std::enable_shared_from_this<Application>
{
public:
	Application(
		std::unique_ptr<IWindow> window,
		std::unique_ptr<IRenderer> renderer,
		std::unique_ptr<IAudioManager> audioManager);
	~Application() = default;

	Application(const Application&) = delete;
	Application& operator=(const Application&) = delete;
	Application(Application&&) = delete;
	Application& operator=(Application&&) = delete;

	void Init() const;
	void Run() const;
	void Update() const;

private:
	void ProcessEvents() const;
	void UpdateLogic(float dt) const;
	void Render() const;

	std::unique_ptr<IWindow> m_window;
	std::unique_ptr<IRenderer> m_renderer;
	std::unique_ptr<IAudioManager> m_audioManager;
};
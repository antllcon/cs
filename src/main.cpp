#include "Windows.h"
#include "stb_console.h"
#include "system/application/Application.h"
#include "system/managers/AudioManager.h"
#include "system/render/OpenglRenderer.h"
#include "system/window/GlfwWindow.h"

#include <memory>

int main()
{
	ConsoleEncoding encoding;

	auto window = std::make_unique<GlfwWindow>();
	auto renderer = std::make_unique<OpenglRenderer>();
	auto audio = std::make_unique<AudioManager>();

	const auto app = std::make_shared<Application>(
		std::move(window),
		std::move(renderer),
		std::move(audio));

	app->Init();
	app->Run();

	return EXIT_SUCCESS;
}
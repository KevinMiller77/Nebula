// Alone in this file, so a program with its own main never links it
#include <Core/Application.h>
#include <Debugging/Instrumentor.h>
#include <Utils/Logging.h>

extern Thane::Application* CreateApplication();

int main() {
    THN_PROFILE_BEGIN_SESSION("Start App", "Thane-Startup.json");
    auto app = CreateApplication();
    THN_PROFILE_END_SESSION();

    LOG_INF("[Application] Running app\n");

    THN_PROFILE_BEGIN_SESSION("Runtime", "Thane-Runtime.json");
    app->Run();
    int exitCode = app->GetExitCode();
    THN_PROFILE_END_SESSION();

    THN_PROFILE_BEGIN_SESSION("Shutdown", "Thane-Shutdown.json");
    delete app;
    THN_PROFILE_END_SESSION();

    return exitCode;
}

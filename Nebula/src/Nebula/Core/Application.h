#pragma once

//Will be ifdef WIN32
#include <Core/PlatformInfo.h>
#include <Core/LayerStack.h>
#include <Core/Window.h>
#include <Core/NebulaCommon.h>
#include <Core/Ref.h>
#include <Core/FramePacer.h>
#include <Utils/Timer.h>
#include <Utils/Logging.h>
#include <ImGui/ImGuiLayer.h>


#include <stdio.h>
#include <string>
#include <vector>
#include <map>
#include <thread>

int main(int argv, char** argc);

namespace Nebula{
    struct ApplicationSpecification
    {
        // Off for games: no ImGui context, overlay or dockspace, and no OnImGuiRender calls
        bool ImGui = true;

        // OnFixedUpdate runs at this rate; time past MaxFixedSteps a frame is dropped
        float FixedStep = 1.0f / 60.0f;
        uint32 MaxFixedSteps = 5;
    };

    class Application
    {
        
    private:
        Timer fps;
        Timer ups;
        float fpsNumber;
        float upsNumber;
        
        float lastFrameTime;

        ApplicationSpecification spec;
        float fixedAccumulator = 0.0f;
        FramePacer pacer;


    protected:
        Ref<Window> window;
        Ref<ImGuiLayer> imGuiLayer;
        bool running = true;
        int exitCode = 0;


        Application* childInstance;
        LayerStack EngLayerStack;

        void Run();
        void OnFixedUpdate(float ts);
        bool OnWindowClose(WindowCloseEvent& e);
        bool OnWindowResize(WindowResizeEvent& e);

    public:
        Application(Application* child, WindowInfo winf, ApplicationSpecification spec = {});
        virtual ~Application();


        void Close();

        inline static Application* Get() { return curEngine; }
        // Null when ApplicationSpecification::ImGui is off
        inline Ref<ImGuiLayer> GetImGuiLayer() { return Get()->imGuiLayer; }
        inline Ref<Window> GetWindow() { return window; }

        //60 times a second
        void OnUpdate(float ts);
        void OnEvent(Event& e);
        // Skips the scripted-input filter in OnEvent
        void InjectEvent(Event& e);
        void OnImGuiRender();

        virtual void OnAppFixedUpdate(float dt) {};
        virtual void OnAppUpdate(float ts) {};
        virtual void OnAppEvent(Event& e) {};
        virtual void OnAppDraw()  {};
        virtual void OnAppImGui() {};

        float GetUPS() { return upsNumber; }
        float GetFPS() { return fpsNumber; }

        float GetFixedStep() const { return spec.FixedStep; }
        // How far this frame is into the next fixed step (0 to 1), for interpolating
        float GetFixedAlpha() const { return fixedAccumulator / spec.FixedStep; }
        

        void SetFPSAvg(float fps) { fpsNumber = fps; }
        void SetUPSAvg(float ups) { upsNumber = ups; }

        // Ends the run after this frame; main returns the code
        void RequestExit(int code = 0) { exitCode = code; running = false; }
        int GetExitCode() const { return exitCode; }

        void PushLayer(Ref<Layer> layer);
        void PushOverlay(Ref<Layer> layer);
        void PopLayer(Ref<Layer> layer);
        void PopOverlay(Ref<Layer> layer);

        bool IsRunning() { return running; }

        //TODO: Reset engine
        virtual void ResetEngine() { EngineSwap(); };

    private:
        static Application* curEngine;
        static std::thread* thr_EngineThreadProc;

        static void EngineSwap();
        void ProcessEvent(Event& e);
        friend int ::main(int argv, char** argc);
    };
}

#include "Autopilot.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <Core/Application.h>
#include <Core/Input.h>
#include <Core/Layer.h>
#include <Debugging/FrameCapture.h>
#include <Events/KeyEvent.h>
#include <Events/MouseEvent.h>
#include <Events/WindowEvent.h>
#include <Utils/Logging.h>
#include <Utils/Random.h>

#define NEB_KEY(name) { #name, KeyCode::name }

namespace Nebula {
    namespace {
        enum class Op {
            Frames, Wait,
            KeyDown, KeyUp, MouseMove, MouseDown, MouseUp, Scroll,
            Resize, Fullscreen, Maximize,
            Capture, Quit, Seed
        };

        struct Command {
            Op Type;
            int Code = 0;
            float A = 0.0f;
            float B = 0.0f;
        };

        const std::vector<std::pair<const char*, KeyCode>> s_KeyNames = {
            NEB_KEY(A), NEB_KEY(B), NEB_KEY(C), NEB_KEY(D), NEB_KEY(E), NEB_KEY(F), NEB_KEY(G), NEB_KEY(H), NEB_KEY(I),
            NEB_KEY(J), NEB_KEY(K), NEB_KEY(L), NEB_KEY(M), NEB_KEY(N), NEB_KEY(O), NEB_KEY(P), NEB_KEY(Q), NEB_KEY(R),
            NEB_KEY(S), NEB_KEY(T), NEB_KEY(U), NEB_KEY(V), NEB_KEY(W), NEB_KEY(X), NEB_KEY(Y), NEB_KEY(Z),
            NEB_KEY(D0), NEB_KEY(D1), NEB_KEY(D2), NEB_KEY(D3), NEB_KEY(D4), NEB_KEY(D5), NEB_KEY(D6), NEB_KEY(D7),
            NEB_KEY(D8), NEB_KEY(D9),
            NEB_KEY(F1), NEB_KEY(F2), NEB_KEY(F3), NEB_KEY(F4), NEB_KEY(F5), NEB_KEY(F6), NEB_KEY(F7), NEB_KEY(F8),
            NEB_KEY(F9), NEB_KEY(F10), NEB_KEY(F11), NEB_KEY(F12),
            NEB_KEY(Space), NEB_KEY(Enter), NEB_KEY(Escape), NEB_KEY(Tab), NEB_KEY(Backspace), NEB_KEY(Insert),
            NEB_KEY(Delete), NEB_KEY(Left), NEB_KEY(Right), NEB_KEY(Up), NEB_KEY(Down), NEB_KEY(PageUp),
            NEB_KEY(PageDown), NEB_KEY(Home), NEB_KEY(End), NEB_KEY(CapsLock), NEB_KEY(ScrollLock), NEB_KEY(NumLock),
            NEB_KEY(PrintScreen), NEB_KEY(Pause),
            NEB_KEY(LeftShift), NEB_KEY(RightShift), NEB_KEY(LeftControl), NEB_KEY(RightControl), NEB_KEY(Alt),
            NEB_KEY(LeftSuper), NEB_KEY(RightSuper),
            NEB_KEY(Apostrophe), NEB_KEY(Comma), NEB_KEY(Minus), NEB_KEY(Period), NEB_KEY(Slash), NEB_KEY(Semicolon),
            NEB_KEY(Equal), NEB_KEY(LeftBracket), NEB_KEY(Backslash), NEB_KEY(RightBracket), NEB_KEY(GraveAccent),
            NEB_KEY(KP0), NEB_KEY(KP1), NEB_KEY(KP2), NEB_KEY(KP3), NEB_KEY(KP4), NEB_KEY(KP5), NEB_KEY(KP6),
            NEB_KEY(KP7), NEB_KEY(KP8), NEB_KEY(KP9), NEB_KEY(KPDecimal), NEB_KEY(KPDivide), NEB_KEY(KPMultiply),
            NEB_KEY(KPSubtract), NEB_KEY(KPAdd), NEB_KEY(KPEnter)
        };

        std::vector<Command> s_Commands;
        size_t s_Next = 0;
        bool s_Playing = false;
        int s_FramesLeft = 0;
        float s_TimeLeft = 0.0f;
        int s_QuitDelay = -1;
        int s_ExitCode = 0;

        uint64_t s_Frame = 0;
        bool s_InTick = false;
        std::ofstream s_Record;
        uint64_t s_RecordedFrame = 1;

        std::string Lower(std::string text) {
            std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return (char)std::tolower(c); });
            return text;
        }

        bool ParseKey(const std::string& name, int& code) {
            for (const auto& [keyName, key] : s_KeyNames) {
                if (Lower(keyName) == Lower(name)) {
                    code = (int)key;
                    return true;
                }
            }

            char* end = nullptr;
            code = (int)std::strtol(name.c_str(), &end, 10);
            return !name.empty() && *end == '\0';
        }

        std::string KeyName(int code) {
            for (const auto& [keyName, key] : s_KeyNames) {
                if ((int)key == code)
                    return keyName;
            }
            return std::to_string(code);
        }

        bool ParseButton(const std::string& name, int& code) {
            std::string lower = Lower(name);
            if (lower == "left") { code = (int)MouseCode::ButtonLeft; return true; }
            if (lower == "right") { code = (int)MouseCode::ButtonRight; return true; }
            if (lower == "middle") { code = (int)MouseCode::ButtonMiddle; return true; }

            char* end = nullptr;
            code = (int)std::strtol(name.c_str(), &end, 10);
            return !name.empty() && *end == '\0' && code >= 0 && code <= 7;
        }

        // Appends the line's commands; taps and clicks become down, one frame, up
        bool ParseLine(std::istringstream& in, std::vector<Command>& out) {
            std::string word;
            in >> word;
            word = Lower(word);

            if (word == "frame") {
                out.push_back({ Op::Frames, 1 });
                return true;
            }
            if (word == "seed") {
                long long seed = 0;
                if (!(in >> seed))
                    return false;
                out.push_back({ Op::Seed, (int)(uint32_t)seed });
                return true;
            }
            if (word == "frames" || word == "quit") {
                int count = word == "frames" ? 1 : 0;
                in >> count;
                out.push_back({ word == "frames" ? Op::Frames : Op::Quit, count });
                return true;
            }
            if (word == "wait") {
                float seconds = 0.0f;
                if (!(in >> seconds))
                    return false;
                out.push_back({ Op::Wait, 0, seconds });
                return true;
            }
            if (word == "key" || word == "mouse") {
                std::string action, target;
                in >> action >> target;
                action = Lower(action);

                if (word == "mouse" && action == "move") {
                    float y = 0.0f;
                    char* end = nullptr;
                    float x = std::strtof(target.c_str(), &end);
                    if (target.empty() || *end != '\0' || !(in >> y))
                        return false;
                    out.push_back({ Op::MouseMove, 0, x, y });
                    return true;
                }

                int code = 0;
                if (!(word == "key" ? ParseKey(target, code) : ParseButton(target, code)))
                    return false;

                Op down = word == "key" ? Op::KeyDown : Op::MouseDown;
                Op up = word == "key" ? Op::KeyUp : Op::MouseUp;
                if (action == "down") {
                    out.push_back({ down, code });
                } else if (action == "up") {
                    out.push_back({ up, code });
                } else if (action == "tap" || action == "click") {
                    out.push_back({ down, code });
                    out.push_back({ Op::Frames, 1 });
                    out.push_back({ up, code });
                } else {
                    return false;
                }
                return true;
            }
            if (word == "scroll" || word == "resize") {
                float a = 0.0f, b = 0.0f;
                if (!(in >> a >> b))
                    return false;
                out.push_back({ word == "scroll" ? Op::Scroll : Op::Resize, 0, a, b });
                return true;
            }

            static const std::pair<const char*, Op> simple[] = {
                { "fullscreen", Op::Fullscreen }, { "maximize", Op::Maximize }, { "capture", Op::Capture }
            };
            for (const auto& [name, op] : simple) {
                if (word == name) {
                    out.push_back({ op });
                    return true;
                }
            }

            return false;
        }

        bool Load(const char* path) {
            std::ifstream file(path);
            if (!file) {
                LOG_ERR("[Autopilot] Could not open %s\n", path);
                return false;
            }

            std::string line;
            for (int number = 1; std::getline(file, line); number++) {
                line = line.substr(0, line.find('#'));
                if (line.find_first_not_of(" \t\r") == std::string::npos)
                    continue;

                std::istringstream in(line);
                if (!ParseLine(in, s_Commands)) {
                    LOG_ERR("[Autopilot] %s:%d: can't read \"%s\"\n", path, number, line.c_str());
                    s_Commands.clear();
                    return false;
                }
            }
            return true;
        }

        void Run(const Command& command) {
            Application* app = Application::Get();
            Ref<Window> window = app->GetWindow();

            switch (command.Type) {
                case Op::KeyDown:
                case Op::KeyUp: {
                    bool pressed = command.Type == Op::KeyDown;
                    Input::InjectKey((KeyCode)command.Code, pressed);
                    if (pressed) {
                        KeyPressedEvent event(command.Code, 0);
                        app->InjectEvent(event);
                    } else {
                        KeyReleasedEvent event(command.Code);
                        app->InjectEvent(event);
                    }
                    break;
                }
                case Op::MouseDown:
                case Op::MouseUp: {
                    bool pressed = command.Type == Op::MouseDown;
                    Input::InjectMouseButton((MouseCode)command.Code, pressed);
                    if (pressed) {
                        MouseButtonPressedEvent event((MouseCode)command.Code);
                        app->InjectEvent(event);
                    } else {
                        MouseButtonReleasedEvent event((MouseCode)command.Code);
                        app->InjectEvent(event);
                    }
                    break;
                }
                case Op::MouseMove: {
                    Input::InjectMousePos(Vec2f(command.A, command.B));
                    MouseMovedEvent event(Vec2f(command.A, command.B));
                    app->InjectEvent(event);
                    break;
                }
                case Op::Scroll: {
                    MouseScrolledEvent event(command.A, command.B);
                    app->InjectEvent(event);
                    break;
                }
                case Op::Resize:     window->SetWindowSize((uint32)command.A, (uint32)command.B); break;
                case Op::Fullscreen: window->ToggleFullscreen(); break;
                case Op::Maximize:   window->MaximizeWindow(); break;
                case Op::Capture: {
                    if (FrameCapture::IsEnabled())
                        FrameCapture::RequestCapture();
                    else
                        LOG_WRN("[Autopilot] capture needs NEBULA_DEBUG_CAP_ENABLED=1\n");
                    break;
                }
                default:
                    break;
            }
        }

        // Events between updates are first seen by the next update; injected ones by the current one
        void RecordLine(const char* line) {
            uint64_t frame = s_InTick ? s_Frame : s_Frame + 1;
            if (frame > s_RecordedFrame) {
                s_Record << "frames " << frame - s_RecordedFrame << "\n";
                s_RecordedFrame = frame;
            }

            s_Record << line;
        }

        void Finish() {
            s_Playing = false;
            Input::SetScripted(false);
            LOG_INF("[Autopilot] Script finished\n");
        }

        // Runs at the start of each update; frames and capture count updates, wait counts real seconds
        void Step(float ts) {
            if (s_FramesLeft > 0 && --s_FramesLeft > 0)
                return;

            if (s_TimeLeft > 0.0f && (s_TimeLeft -= ts) > 0.0f)
                return;

            while (s_Next < s_Commands.size()) {
                const Command& command = s_Commands[s_Next++];

                switch (command.Type) {
                    case Op::Frames:
                        s_FramesLeft = command.Code;
                        return;
                    case Op::Wait:
                        s_TimeLeft = command.A;
                        return;
                    case Op::Capture:
                        Run(command);
                        s_FramesLeft = 1;
                        return;
                    case Op::Quit:
                        // GL hands captures to the writer a few frames late
                        s_QuitDelay = FrameCapture::IsEnabled() ? 3 : 0;
                        s_ExitCode = command.Code;
                        return;
                    case Op::Seed:
                        break;
                    default:
                        Run(command);
                        break;
                }
            }

            Finish();
        }

        // Pushed first, so it updates before every other layer and the app
        class PlayerLayer : public Layer {
        public:
            PlayerLayer() : Layer("Autopilot") {}

            void OnUpdate(float ts) override {
                s_Frame++;

                if (s_Record.is_open() && ts > 0.05f)
                    s_Record << "# hitch: frame " << s_Frame << " took " << ts * 1000.0f << " ms\n";

                if (s_QuitDelay >= 0) {
                    if (s_QuitDelay-- == 0) {
                        Application::Get()->RequestExit(s_ExitCode);
                        if (s_Record.is_open()) {
                            s_InTick = true;
                            RecordLine(("quit " + std::to_string(s_ExitCode) + "\n").c_str());
                            s_InTick = false;
                        }
                    }
                    return;
                }

                if (s_Playing) {
                    s_InTick = true;
                    Step(ts);
                    s_InTick = false;
                }
            }
        };

        // Pushed as the top overlay, so it sees events before anything can handle them
        class RecorderLayer : public Layer {
        public:
            RecorderLayer() : Layer("Autopilot Recorder") {}

            void OnEvent(Event& event) override {
                char line[96] = {};
                switch (event.GetEventType()) {
                    case EventType::KeyPressed:
                    case EventType::KeyReleased: {
                        bool pressed = event.GetEventType() == EventType::KeyPressed;
                        std::snprintf(line, sizeof(line), "key %s %s\n", pressed ? "down" : "up", KeyName(((KeyEvent&)event).GetKeyCode()).c_str());
                        break;
                    }
                    case EventType::MouseButtonPressed:
                    case EventType::MouseButtonReleased: {
                        bool pressed = event.GetEventType() == EventType::MouseButtonPressed;
                        std::snprintf(line, sizeof(line), "mouse %s %d\n", pressed ? "down" : "up", (int)((MouseButtonEvent&)event).getButton());
                        break;
                    }
                    case EventType::MouseMoved: {
                        Vec2f pos = ((MouseMovedEvent&)event).getPos();
                        std::snprintf(line, sizeof(line), "mouse move %.9g %.9g\n", pos.X, pos.Y);
                        break;
                    }
                    case EventType::MouseScrolled: {
                        MouseScrolledEvent& scroll = (MouseScrolledEvent&)event;
                        std::snprintf(line, sizeof(line), "scroll %.9g %.9g\n", scroll.GetXOffset(), scroll.GetYOffset());
                        break;
                    }
                    case EventType::WindowResize: {
                        Vec2u size = ((WindowResizeEvent&)event).GetScreenSize();
                        if (size.X == 0 || size.Y == 0)
                            return;
                        std::snprintf(line, sizeof(line), "resize %u %u\n", size.X, size.Y);
                        break;
                    }
                    case EventType::WindowClose:
                        std::snprintf(line, sizeof(line), "quit\n");
                        break;
                    default:
                        return;
                }

                RecordLine(line);
                if (event.GetEventType() == EventType::WindowClose)
                    s_Record.flush();
            }
        };
    }

    void Autopilot::Init() {
        if (const char* value = std::getenv("NEBULA_DEBUG_SEED"))
            Random::Seed((uint32_t)std::strtoul(value, nullptr, 10));

        Application* app = Application::Get();

        const char* path = std::getenv("NEBULA_DEBUG_SCRIPT");
        if (path && Load(path)) {
            for (const Command& command : s_Commands) {
                if (command.Type == Op::Seed)
                    Random::Seed((uint32_t)command.Code);
            }

            s_Playing = true;
            Input::SetScripted(true);
            LOG_INF("[Autopilot] Playing %s (%zu commands)\n", path, s_Commands.size());
        }

        if (const char* recordPath = std::getenv("NEBULA_DEBUG_RECORD")) {
            s_Record.open(recordPath);
            if (s_Record) {
                s_Record << "# Nebula input recording\n";
                s_Record << "seed " << Random::GetSeed() << "\n";
                app->PushOverlay(CreateRef<RecorderLayer>());
                LOG_INF("[Autopilot] Recording to %s\n", recordPath);
            } else {
                LOG_ERR("[Autopilot] Could not write %s\n", recordPath);
            }
        }

        if (s_Playing || s_Record.is_open())
            app->PushLayer(CreateRef<PlayerLayer>());
    }
}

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
#include <Debugging/DebugVariables.h>
#include <Debugging/FrameCapture.h>
#include <Events/KeyEvent.h>
#include <Events/MouseEvent.h>
#include <Events/WindowEvent.h>
#include <Utils/Logging.h>
#include <Utils/Random.h>

#define THN_KEY(name) { #name, KeyCode::name }

namespace Thane {
    namespace {
        namespace Words {
            constexpr char Seed[]       = "seed";
            constexpr char Wait[]       = "wait";
            constexpr char Frame[]      = "frame";
            constexpr char Frames[]     = "frames";
            constexpr char Quit[]       = "quit";

            constexpr char Key[]        = "key";
            constexpr char Mouse[]      = "mouse";
            constexpr char Scroll[]     = "scroll";

            constexpr char Resize[]     = "resize";
            constexpr char Fullscreen[] = "fullscreen";
            constexpr char Maximize[]   = "maximize";
            constexpr char Capture[]    = "capture";
        }

        namespace Actions {
            constexpr char Down[]  = "down";
            constexpr char Up[]    = "up";
            constexpr char Move[]  = "move";

            constexpr char Tap[]   = "tap";
            constexpr char Click[] = "click";
        }

        namespace Buttons {
            constexpr char Left[]   = "left";
            constexpr char Right[]  = "right";
            constexpr char Middle[] = "middle";
        }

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
            THN_KEY(A), THN_KEY(B), THN_KEY(C), THN_KEY(D), THN_KEY(E), THN_KEY(F), THN_KEY(G), THN_KEY(H), THN_KEY(I),
            THN_KEY(J), THN_KEY(K), THN_KEY(L), THN_KEY(M), THN_KEY(N), THN_KEY(O), THN_KEY(P), THN_KEY(Q), THN_KEY(R),
            THN_KEY(S), THN_KEY(T), THN_KEY(U), THN_KEY(V), THN_KEY(W), THN_KEY(X), THN_KEY(Y), THN_KEY(Z),
            THN_KEY(D0), THN_KEY(D1), THN_KEY(D2), THN_KEY(D3), THN_KEY(D4), THN_KEY(D5), THN_KEY(D6), THN_KEY(D7),
            THN_KEY(D8), THN_KEY(D9),
            THN_KEY(F1), THN_KEY(F2), THN_KEY(F3), THN_KEY(F4), THN_KEY(F5), THN_KEY(F6), THN_KEY(F7), THN_KEY(F8),
            THN_KEY(F9), THN_KEY(F10), THN_KEY(F11), THN_KEY(F12),
            THN_KEY(Space), THN_KEY(Enter), THN_KEY(Escape), THN_KEY(Tab), THN_KEY(Backspace), THN_KEY(Insert),
            THN_KEY(Delete), THN_KEY(Left), THN_KEY(Right), THN_KEY(Up), THN_KEY(Down), THN_KEY(PageUp),
            THN_KEY(PageDown), THN_KEY(Home), THN_KEY(End), THN_KEY(CapsLock), THN_KEY(ScrollLock), THN_KEY(NumLock),
            THN_KEY(PrintScreen), THN_KEY(Pause),
            THN_KEY(LeftShift), THN_KEY(RightShift), THN_KEY(LeftControl), THN_KEY(RightControl), THN_KEY(Alt),
            THN_KEY(LeftSuper), THN_KEY(RightSuper),
            THN_KEY(Apostrophe), THN_KEY(Comma), THN_KEY(Minus), THN_KEY(Period), THN_KEY(Slash), THN_KEY(Semicolon),
            THN_KEY(Equal), THN_KEY(LeftBracket), THN_KEY(Backslash), THN_KEY(RightBracket), THN_KEY(GraveAccent),
            THN_KEY(KP0), THN_KEY(KP1), THN_KEY(KP2), THN_KEY(KP3), THN_KEY(KP4), THN_KEY(KP5), THN_KEY(KP6),
            THN_KEY(KP7), THN_KEY(KP8), THN_KEY(KP9), THN_KEY(KPDecimal), THN_KEY(KPDivide), THN_KEY(KPMultiply),
            THN_KEY(KPSubtract), THN_KEY(KPAdd), THN_KEY(KPEnter)
        };

        constexpr int GLCaptureLagFrames = 3;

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
            if (lower == Buttons::Left) { code = (int)MouseCode::ButtonLeft; return true; }
            if (lower == Buttons::Right) { code = (int)MouseCode::ButtonRight; return true; }
            if (lower == Buttons::Middle) { code = (int)MouseCode::ButtonMiddle; return true; }

            char* end = nullptr;
            code = (int)std::strtol(name.c_str(), &end, 10);
            return !name.empty() && *end == '\0' && code >= 0 && code <= 7;
        }

        bool ParseLine(std::istringstream& in, std::vector<Command>& out) {
            std::string word;
            in >> word;
            word = Lower(word);

            if (word == Words::Frame) {
                out.push_back({ Op::Frames, 1 });
                return true;
            }
            if (word == Words::Seed) {
                long long seed = 0;
                if (!(in >> seed))
                    return false;
                out.push_back({ Op::Seed, (int)(uint32_t)seed });
                return true;
            }
            if (word == Words::Frames || word == Words::Quit) {
                int count = word == Words::Frames ? 1 : 0;
                in >> count;
                out.push_back({ word == Words::Frames ? Op::Frames : Op::Quit, count });
                return true;
            }
            if (word == Words::Wait) {
                float seconds = 0.0f;
                if (!(in >> seconds))
                    return false;
                out.push_back({ Op::Wait, 0, seconds });
                return true;
            }
            if (word == Words::Key || word == Words::Mouse) {
                std::string action, target;
                in >> action >> target;
                action = Lower(action);

                if (word == Words::Mouse && action == Actions::Move) {
                    float y = 0.0f;
                    char* end = nullptr;
                    float x = std::strtof(target.c_str(), &end);
                    if (target.empty() || *end != '\0' || !(in >> y))
                        return false;
                    out.push_back({ Op::MouseMove, 0, x, y });
                    return true;
                }

                int code = 0;
                if (!(word == Words::Key ? ParseKey(target, code) : ParseButton(target, code)))
                    return false;

                Op down = word == Words::Key ? Op::KeyDown : Op::MouseDown;
                Op up = word == Words::Key ? Op::KeyUp : Op::MouseUp;
                if (action == Actions::Down) {
                    out.push_back({ down, code });
                } else if (action == Actions::Up) {
                    out.push_back({ up, code });
                } else if (action == Actions::Tap || action == Actions::Click) {
                    out.push_back({ down, code });
                    out.push_back({ Op::Frames, 1 });
                    out.push_back({ up, code });
                } else {
                    return false;
                }
                return true;
            }
            if (word == Words::Scroll || word == Words::Resize) {
                float a = 0.0f, b = 0.0f;
                if (!(in >> a >> b))
                    return false;
                out.push_back({ word == Words::Scroll ? Op::Scroll : Op::Resize, 0, a, b });
                return true;
            }

            static const std::pair<const char*, Op> simple[] = {
                { Words::Fullscreen, Op::Fullscreen }, { Words::Maximize, Op::Maximize }, { Words::Capture, Op::Capture }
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
                        LOG_WRN("[Autopilot] capture needs THANE_DEBUG_CAP_ENABLED=1\n");
                    break;
                }
                default:
                    break;
            }
        }

        void RecordLine(const char* line) {
            uint64_t frame = s_InTick ? s_Frame : s_Frame + 1;
            if (frame > s_RecordedFrame) {
                s_Record << Words::Frames << ' ' << frame - s_RecordedFrame << "\n";
                s_RecordedFrame = frame;
            }

            s_Record << line;
        }

        void Finish() {
            s_Playing = false;
            Input::SetScripted(false);
            LOG_INF("[Autopilot] Script finished\n");
        }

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
                        s_QuitDelay = FrameCapture::IsEnabled() ? GLCaptureLagFrames : 0;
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
                            RecordLine((std::string(Words::Quit) + " " + std::to_string(s_ExitCode) + "\n").c_str());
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
                        std::snprintf(line, sizeof(line), "%s %s %s\n", Words::Key, pressed ? Actions::Down : Actions::Up, KeyName(((KeyEvent&)event).GetKeyCode()).c_str());
                        break;
                    }
                    case EventType::MouseButtonPressed:
                    case EventType::MouseButtonReleased: {
                        bool pressed = event.GetEventType() == EventType::MouseButtonPressed;
                        std::snprintf(line, sizeof(line), "%s %s %d\n", Words::Mouse, pressed ? Actions::Down : Actions::Up, (int)((MouseButtonEvent&)event).getButton());
                        break;
                    }
                    case EventType::MouseMoved: {
                        Vec2f pos = ((MouseMovedEvent&)event).getPos();
                        std::snprintf(line, sizeof(line), "%s %s %.9g %.9g\n", Words::Mouse, Actions::Move, pos.X, pos.Y);
                        break;
                    }
                    case EventType::MouseScrolled: {
                        MouseScrolledEvent& scroll = (MouseScrolledEvent&)event;
                        std::snprintf(line, sizeof(line), "%s %.9g %.9g\n", Words::Scroll, scroll.GetXOffset(), scroll.GetYOffset());
                        break;
                    }
                    case EventType::WindowResize: {
                        Vec2u size = ((WindowResizeEvent&)event).GetScreenSize();
                        if (size.X == 0 || size.Y == 0)
                            return;
                        std::snprintf(line, sizeof(line), "%s %u %u\n", Words::Resize, size.X, size.Y);
                        break;
                    }
                    case EventType::WindowClose:
                        std::snprintf(line, sizeof(line), "%s\n", Words::Quit);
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
        if (const char* value = std::getenv(DebugVariables::Seed))
            Random::Seed((uint32_t)std::strtoul(value, nullptr, 10));

        Application* app = Application::Get();

        const char* path = std::getenv(DebugVariables::Script);
        if (path && Load(path)) {
            for (const Command& command : s_Commands) {
                if (command.Type == Op::Seed)
                    Random::Seed((uint32_t)command.Code);
            }

            s_Playing = true;
            Input::SetScripted(true);
            LOG_INF("[Autopilot] Playing %s (%zu commands)\n", path, s_Commands.size());
        }

        if (const char* recordPath = std::getenv(DebugVariables::Record)) {
            s_Record.open(recordPath);
            if (s_Record) {
                s_Record << "# Thane input recording\n";
                s_Record << Words::Seed << ' ' << Random::GetSeed() << "\n";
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

#include "Autopilot.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <Actions/Actions.h>
#include <Core/Application.h>
#include <Core/Input.h>
#include <Core/Layer.h>
#include <Debugging/DebugVariables.h>
#include <Debugging/FrameCapture.h>
#include <Events/GamepadEvent.h>
#include <Events/InputCodes.h>
#include <Events/KeyEvent.h>
#include <Events/MouseEvent.h>
#include <Events/WindowEvent.h>
#include <Utils/Logging.h>
#include <Utils/Random.h>
#include <Utils/StringOps.h>

namespace Thane {
    namespace {
        Str( seed       );
        Str( wait       );
        Str( frame      );
        Str( frames     );
        Str( quit       );

        Str( key        );
        Str( mouse      );
        Str( scroll     );
        Str( pad        );

        Str( resize     );
        Str( fullscreen );
        Str( maximize   );
        Str( capture    );

        Str( down       );
        Str( up         );
        Str( move       );

        Str( tap        );
        Str( click      );

        Str( focus      );
        Str( found      );
        Str( lost       );
        Str( back       );

        enum class Op {
            Frames, Wait,
            KeyDown, KeyUp, MouseMove, MouseDown, MouseUp, Scroll, Pad, PadFound, PadLost, Focus,
            Resize, Fullscreen, Maximize,
            Capture, Quit, Seed
        };

        struct Command {
            Op Type;

            int Code = 0;

            float A = 0.0f;
            float B = 0.0f;

            int Gamepad = 0;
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

        template<typename T>
        bool ParseCode(const EnumNames<T>& names, const std::string& name, int& code) {
            for (const auto& [value, valueName] : names) {
                if (ToLowercase(valueName) == ToLowercase(name)) {
                    code = (int)value;
                    return true;
                }
            }

            char* end = nullptr;
            code = (int)std::strtol(name.c_str(), &end, 10);
            return !name.empty() && *end == '\0';
        }

        bool ParseKey(const std::string& name, int& code) {
            return ParseCode(InputCode::GetKeyNames(), name, code);
        }

        std::string KeyName(int code) {
            for (const auto& [key, keyName] : InputCode::GetKeyNames()) {
                if ((int)key == code)
                    return keyName;
            }
            return std::to_string(code);
        }

        bool ParseButton(const std::string& name, int& code) {
            return ParseCode(InputCode::GetMouseNames(), name, code) && code >= (int)MouseCode::Button0 && code <= (int)MouseCode::Button7;
        }

        bool ParseGamepadInput(const std::string& name, int& code) {
            return ParseCode(InputCode::GetGamepadNames(), name, code) && code >= 0 && code <= (int)GamepadCode::RightTrigger;
        }

        bool ParsePad(std::istringstream& in, std::vector<Command>& out) {
            std::string action, target;
            in >> action >> target;
            action = ToLowercase(action);

            if (action == Str::found) {
                std::string name;
                in >> name;

                GamepadKind kind = GamepadKind::Xbox;
                bool isKnown = FindByName(GamepadKindNames, name, kind);
                out.push_back({ Op::PadFound, (int)kind, 0.0f, 0.0f, std::atoi(target.c_str()) });
                return isKnown;
            }

            if (action == Str::lost) {
                out.push_back({ Op::PadLost, std::atoi(target.c_str()) });
                return true;
            }

            int code = 0;
            if (!ParseGamepadInput(target, code))
                return false;

            float x = 0.0f, y = 0.0f;
            if (action == Str::move && !(in >> x >> y))
                return false;

            int gamepad = 0;
            in >> gamepad;

            Command down = { Op::Pad, code, 1.0f, 0.0f, gamepad };
            Command up = { Op::Pad, code, 0.0f, 0.0f, gamepad };

            if (action == Str::down) {
                out.push_back(down);
            } else if (action == Str::up) {
                out.push_back(up);
            } else if (action == Str::tap) {
                out.push_back(down);
                out.push_back({ Op::Frames, 1 });
                out.push_back(up);
            } else if (action == Str::move) {
                out.push_back({ Op::Pad, code, x, y, gamepad });
            } else {
                return false;
            }

            return true;
        }

        bool ParseLine(std::istringstream& in, std::vector<Command>& out) {
            std::string word;
            in >> word;
            word = ToLowercase(word);

            if (word == Str::frame) {
                out.push_back({ Op::Frames, 1 });
                return true;
            }
            if (word == Str::seed) {
                long long seed = 0;
                if (!(in >> seed))
                    return false;
                out.push_back({ Op::Seed, (int)(uint32_t)seed });
                return true;
            }
            if (word == Str::frames || word == Str::quit) {
                int count = word == Str::frames ? 1 : 0;
                in >> count;
                out.push_back({ word == Str::frames ? Op::Frames : Op::Quit, count });
                return true;
            }
            if (word == Str::wait) {
                float seconds = 0.0f;
                if (!(in >> seconds))
                    return false;
                out.push_back({ Op::Wait, 0, seconds });
                return true;
            }
            if (word == Str::key || word == Str::mouse) {
                std::string action, target;
                in >> action >> target;
                action = ToLowercase(action);

                if (word == Str::mouse && action == Str::move) {
                    float y = 0.0f;
                    char* end = nullptr;
                    float x = std::strtof(target.c_str(), &end);
                    if (target.empty() || *end != '\0' || !(in >> y))
                        return false;
                    out.push_back({ Op::MouseMove, 0, x, y });
                    return true;
                }

                int code = 0;
                if (!(word == Str::key ? ParseKey(target, code) : ParseButton(target, code)))
                    return false;

                Op down = word == Str::key ? Op::KeyDown : Op::MouseDown;
                Op up = word == Str::key ? Op::KeyUp : Op::MouseUp;
                if (action == Str::down) {
                    out.push_back({ down, code });
                } else if (action == Str::up) {
                    out.push_back({ up, code });
                } else if (action == Str::tap || action == Str::click) {
                    out.push_back({ down, code });
                    out.push_back({ Op::Frames, 1 });
                    out.push_back({ up, code });
                } else {
                    return false;
                }
                return true;
            }
            if (word == Str::pad)
                return ParsePad(in, out);
            if (word == Str::focus) {
                std::string change;
                in >> change;
                change = ToLowercase(change);

                out.push_back({ Op::Focus, change == Str::back ? 1 : 0 });
                return change == Str::lost || change == Str::back;
            }
            if (word == Str::scroll || word == Str::resize) {
                float a = 0.0f, b = 0.0f;
                if (!(in >> a >> b))
                    return false;
                out.push_back({ word == Str::scroll ? Op::Scroll : Op::Resize, 0, a, b });
                return true;
            }

            static const std::pair<const char*, Op> simple[] = {
                { Str::fullscreen, Op::Fullscreen }, { Str::maximize, Op::Maximize }, { Str::capture, Op::Capture }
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
                case Op::Pad: {
                    GamepadInputEvent event(command.Gamepad, (GamepadCode)command.Code, Vec2f(command.A, command.B));
                    app->InjectEvent(event);
                    break;
                }
                case Op::PadFound: {
                    GamepadFoundEvent event(command.Gamepad, (GamepadKind)command.Code);
                    app->InjectEvent(event);
                    break;
                }
                case Op::PadLost: {
                    GamepadLostEvent event(command.Code);
                    app->InjectEvent(event);
                    break;
                }
                case Op::Focus:      Actions::SetFocus(command.Code == 1); break;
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
                s_Record << Str::frames << ' ' << frame - s_RecordedFrame << "\n";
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
                            RecordLine((std::string(Str::quit) + " " + std::to_string(s_ExitCode) + "\n").c_str());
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

            void OnPlatformEvent(Event& event) override {
                char line[96] = {};
                switch (event.GetEventType()) {
                    case EventType::KeyPressed:
                    case EventType::KeyReleased: {
                        bool pressed = event.GetEventType() == EventType::KeyPressed;
                        std::snprintf(line, sizeof(line), "%s %s %s\n", Str::key, pressed ? Str::down : Str::up, KeyName(((KeyEvent&)event).GetKeyCode()).c_str());
                        break;
                    }
                    case EventType::MouseButtonPressed:
                    case EventType::MouseButtonReleased: {
                        bool pressed = event.GetEventType() == EventType::MouseButtonPressed;
                        std::snprintf(line, sizeof(line), "%s %s %d\n", Str::mouse, pressed ? Str::down : Str::up, (int)((MouseButtonEvent&)event).GetButton());
                        break;
                    }
                    case EventType::MouseMoved: {
                        Vec2f pos = ((MouseMovedEvent&)event).getPos();
                        std::snprintf(line, sizeof(line), "%s %s %.9g %.9g\n", Str::mouse, Str::move, pos.X, pos.Y);
                        break;
                    }
                    case EventType::MouseScrolled: {
                        MouseScrolledEvent& scroll = (MouseScrolledEvent&)event;
                        std::snprintf(line, sizeof(line), "%s %.9g %.9g\n", Str::scroll, scroll.GetXOffset(), scroll.GetYOffset());
                        break;
                    }
                    case EventType::GamepadInput: {
                        GamepadInputEvent& input = (GamepadInputEvent&)event;
                        const std::string& name = InputCode::GetGamepadNames().at(input.GetInput());
                        std::snprintf(line, sizeof(line), "%s %s %s %.9g %.9g %d\n", Str::pad, Str::move, name.c_str(), input.GetValue().X, input.GetValue().Y, input.GetGamepad());
                        break;
                    }
                    case EventType::GamepadFound: {
                        GamepadFoundEvent& gamepad = (GamepadFoundEvent&)event;
                        std::snprintf(line, sizeof(line), "%s %s %d %s\n", Str::pad, Str::found, gamepad.GetGamepad(), GamepadKindNames.at(gamepad.GetKind()).c_str());
                        break;
                    }
                    case EventType::GamepadLost:
                        std::snprintf(line, sizeof(line), "%s %s %d\n", Str::pad, Str::lost, ((GamepadLostEvent&)event).GetGamepad());
                        break;
                    case EventType::WindowLostFocus:
                    case EventType::WindowFocus: {
                        if (Input::IsScripted())
                            return;
                        bool hasFocus = event.GetEventType() == EventType::WindowFocus;
                        std::snprintf(line, sizeof(line), "%s %s\n", Str::focus, hasFocus ? Str::back : Str::lost);
                        break;
                    }
                    case EventType::WindowResize: {
                        Vec2u size = ((WindowResizeEvent&)event).GetScreenSize();
                        if (size.X == 0 || size.Y == 0)
                            return;
                        std::snprintf(line, sizeof(line), "%s %u %u\n", Str::resize, size.X, size.Y);
                        break;
                    }
                    case EventType::WindowClose:
                        std::snprintf(line, sizeof(line), "%s\n", Str::quit);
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
                s_Record << Str::seed << ' ' << Random::GetSeed() << "\n";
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

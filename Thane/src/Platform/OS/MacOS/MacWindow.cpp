#define NS_PRIVATE_IMPLEMENTATION
#define MTL_PRIVATE_IMPLEMENTATION
#define MTK_PRIVATE_IMPLEMENTATION
#define CA_PRIVATE_IMPLEMENTATION

#include "MacWindow.h"
#include "MacInput.h"
#include "../../Graphics/Metal/MetalContext.h"

#include <Metal/Metal.hpp>
#include <MetalKit/MetalKit.hpp>
#include <AppKit/AppKit.hpp>
#include <GameController/GameController.hpp>
#include <Foundation/Foundation.hpp>
#include <IOKit/hidsystem/IOLLEvent.h>

#include <Events/InputCodes.h>
#include <Events/KeyEvent.h>
#include <Debugging/DebugVariables.h>
#include <Utils/Logging.h>
#include <Platform/Graphics/Metal/MetalRendererAPI.h>
#include <Platform/Graphics/Metal/MetalContext.h>
#include <Debugging/Instrumentor.h>
#include <Debugging/FrameCapture.h>

#include <cstdlib>
#include <cstring>
#include <utility>

namespace Thane {

    namespace Notifications {
        constexpr char AppDidFinishLaunching[] = "NSApplicationDidFinishLaunchingNotification";

        constexpr char DidResize[]             = "NSWindowDidResizeNotification";
        constexpr char DidZoom[]               = "NSWindowDidZoomNotification";
        constexpr char WillClose[]             = "NSWindowWillCloseNotification";

        constexpr char WillEnterFullScreen[]   = "NSWindowWillEnterFullScreenNotification";
        constexpr char DidEnterFullScreen[]    = "NSWindowDidEnterFullScreenNotification";
        constexpr char WillExitFullScreen[]    = "NSWindowWillExitFullScreenNotification";
        constexpr char DidExitFullScreen[]     = "NSWindowDidExitFullScreenNotification";

        constexpr char DidMiniaturize[]        = "NSWindowDidMiniaturizeNotification";
        constexpr char DidDeminiaturize[]      = "NSWindowDidDeminiaturizeNotification";

        constexpr char DidBecomeKey[]          = "NSWindowDidBecomeKeyNotification";
        constexpr char DidResignKey[]          = "NSWindowDidResignKeyNotification";
    }

    static constexpr char s_GPUTracePath[] = "Thane.gputrace";

    static constexpr NS::Point s_StartPosition = { 100, 100 };

    // Modifier keys only report their combined state, not which one changed
    static const std::pair<NS::UInteger, KeyCode> s_Modifiers[] = {
        { NS::EventModifierFlagCapsLock,   KeyCode::CapsLock },
        { NX_DEVICELSHIFTKEYMASK,          KeyCode::LeftShift },
        { NX_DEVICERSHIFTKEYMASK,          KeyCode::RightShift },
        { NX_DEVICELCTLKEYMASK,            KeyCode::LeftControl },
        { NX_DEVICERCTLKEYMASK,            KeyCode::RightControl },
        { NX_DEVICELALTKEYMASK,            KeyCode::Alt },
        { NX_DEVICERALTKEYMASK,            KeyCode::Alt },
        { NX_DEVICELCMDKEYMASK,            KeyCode::LeftSuper },
        { NX_DEVICERCMDKEYMASK,            KeyCode::RightSuper },
        { NS::EventModifierFlagNumericPad, KeyCode::NumLock }
    };

    static NS::UInteger s_HeldModifiers = 0;
    static int s_KeyRepeats = 0;

    static bool OpensInBackground() {
        const char* value = std::getenv(DebugVariables::Background);
        return value && std::strcmp(value, "1") == 0;
    }

    Vec2f s_CurrentMouseLocation = Vec2(0.0f, 0.0f);

    // Instantiate static data
    MacData MacWindow::m_Data;

    /* Mac Metal Context Internal below */
    void MetalContext::SetVSync_Int(bool vsync) {}
    bool MetalContext::SwapBuffers_Int() { return false; }
    bool MetalContext::InitContext_Int(void* window) {
        m_MainView = (MTK::View*)(((NS::Window*)window)->contentView());
        m_MainRenderPassDescriptor = m_MainView->currentRenderPassDescriptor();
        m_MainRenderPassDescriptor->retain();
        
        return (m_MainView != nullptr && m_MainRenderPassDescriptor != nullptr);
    }

   /* End Mac Metal Context Internal */
    void MacWindow::handleNotification(NS::Notification* pNotification) {
        if (pNotification == nullptr) {
            return;
        }

        void* object = pNotification->object();
        if (object != m_Application && object != m_Window) {
            return;
        }

        // Application launched, lets try to create a window
        std::string name = pNotification->name()->utf8String();
        if (name == Notifications::AppDidFinishLaunching) {
            LOG_INF("[MacOS] App launched. Stopping the app to take control of main event loop.\n");
            
        }

        // Window closed, we should likely terminate.
        if (name == Notifications::WillClose) {
            LOG_INF("[MacOS] App terminating\n");
            // Window closed, we should likely close the app
            WindowCloseEvent event = WindowCloseEvent();
            m_Data.EventCallback(event);
        }

        // Window changed size
        if (name == Notifications::DidResize)
            QueueResize();

        if (name == Notifications::DidBecomeKey) {
            WindowFocusEvent event;
            m_Data.EventCallback(event);
        }

        if (name == Notifications::DidResignKey) {
            s_HeldModifiers = 0;

            WindowLostFocusEvent event;
            m_Data.EventCallback(event);
        }

        // Zoom (double-click title bar) and fullscreen transitions also resize
        // the window and invalidate the current drawable. Force a descriptor
        // refresh by nulling the main render pass so Prepare() fetches a fresh
        // one, and treat it as a pending resize just like a drag resize.
        if (name == Notifications::DidZoom ||
            name == Notifications::WillEnterFullScreen ||
            name == Notifications::DidEnterFullScreen ||
            name == Notifications::WillExitFullScreen ||
            name == Notifications::DidExitFullScreen)
        {
            LOG_INF("[MacOS] Window zoom/fullscreen transition: %s\n", name.c_str());

            QueueResize();

            // Null the retained render pass descriptor so Prepare() is forced
            // to call currentRenderPassDescriptor() on the new drawable.
            MetalRendererAPI::InvalidateMainRenderPass();
        }

        if (name == Notifications::DidMiniaturize)
            m_Data.minimized = true;

        if (name == Notifications::DidDeminiaturize) {
            m_Data.minimized = false;
            m_Data.wasMinimized = true;
        }

        if (name == Notifications::DidEnterFullScreen)
            m_Data.fullscreen = true;

        if (name == Notifications::DidExitFullScreen)
            m_Data.fullscreen = false;

        if (name == Notifications::DidZoom || name == Notifications::DidResize)
            m_Data.maximized = m_Window->isZoomed();

        // TODO (Kevin): Support more notification types
    }

    // Sizes leave out the title bar, as on Windows
    void MacWindow::QueueResize() {
        NS::Size size = m_Window->contentView()->frame().size;

        m_PendingWidth = (uint32)size.width;
        m_PendingHeight = (uint32)size.height;
        m_HasPendingResize = true;
    }

    /* End App Delegate Internal */
    NS::Event* MacWindow::HandleEvent_Int(NS::Event* event) {
        if (event == nullptr) {
            return nullptr;
        }

        NS::EventType type = event->type();
        // If event is a close event, close the window
        switch (type) {
            case(NS::EventTypeApplicationDefined):
            case(NS::EventTypeSystemDefined):
            case(NS::EventTypeAppKitDefined):
            case(NS::EventTypePeriodic): 
            {
                NS::EventSubtype subtype = event->subtype();
                break;
            }

            /*
                Mouse events
            */
            case (NS::EventTypeRightMouseDown): 
            case (NS::EventTypeLeftMouseDown): 
            case (NS::EventTypeOtherMouseDown): {
                MouseCode key;
                if (type == NS::EventTypeRightMouseDown) {
                    key = MouseCode::ButtonRight;
                } else if (type == NS::EventTypeLeftMouseDown) {
                    key = MouseCode::ButtonLeft;
                } else {
                    NS::Integer buttonNumber = event->m_ButtonNumber();
                    key = buttonNumber == 2 ? MouseCode::ButtonMiddle 
                        : buttonNumber == 3 ? MouseCode::ButtonLast : MouseCode::ButtonNext;
                }

                MouseButtonPressedEvent event(key);
                m_Data.EventCallback(event);
                break;
            }
            case (NS::EventTypeLeftMouseUp):
            case (NS::EventTypeRightMouseUp):
            case (NS::EventTypeOtherMouseUp): {
                MouseCode key;
                if (type == NS::EventTypeRightMouseUp) {
                    key = MouseCode::ButtonRight;
                } else if (type == NS::EventTypeLeftMouseUp) {
                    key = MouseCode::ButtonLeft;
                } else {
                    NS::Integer buttonNumber = event->m_ButtonNumber();
                    key = buttonNumber == 2 ? MouseCode::ButtonMiddle
                        : buttonNumber == 3 ? MouseCode::ButtonLast : MouseCode::ButtonNext;
                }

                MouseButtonReleasedEvent event(key);
                m_Data.EventCallback(event);
                break;
            }
            case (NS::EventTypeLeftMouseDragged):
            case (NS::EventTypeRightMouseDragged):
            case (NS::EventTypeOtherMouseDragged): {
                NS::Point location = event->m_MouseLocation();
                Vec2f pos = Vec2f(location.x, m_Data.height - location.y);
                MouseMovedEvent event(pos);
                m_Data.EventCallback(event);

                s_CurrentMouseLocation = pos;
                break;
            }

            case (NS::EventTypeScrollWheel): {
                NS::Point location = event->m_MouseLocation();
                NS::Float deltaX = event->m_DeltaX();
                NS::Float deltaY = event->m_DeltaY();
                MouseScrolledEvent event(deltaX, deltaY);
                m_Data.EventCallback(event);
                break;
            }
            case (NS::EventTypeMouseMoved): {
                NS::Point location = event->m_MouseLocation();
                Vec2f pos = Vec2f(location.x, m_Data.height - location.y);
                MouseMovedEvent event(pos);
                m_Data.EventCallback(event);

                s_CurrentMouseLocation = pos;
                break;
            }

            /*
                Keyboard events
            */

            case(NS::EventTypeKeyDown): {
                auto appleKeycode = event->kb_Keycode();

                if (MacInput::KeyCodeMapMacToThane.find(appleKeycode) != MacInput::KeyCodeMapMacToThane.end()) {
                    KeyCode thaneKeycode = MacInput::KeyCodeMapMacToThane[appleKeycode];

                    #if THN_PROFILE
                    if(!Input::IsKeyPressed(thaneKeycode) && thaneKeycode == KeyCode::M) {
                        m_CaptureManager->isCapturing() ? EndCapture() : StartCapture();
                    }
                    #endif

                    s_KeyRepeats = event->kb_ARepeat() ? s_KeyRepeats + 1 : 0;
                    KeyPressedEvent pressed((int)thaneKeycode, s_KeyRepeats);
                    m_Data.EventCallback(pressed);
                }
                break;
            }
            case(NS::EventTypeKeyUp): {
                auto appleKeycode = event->kb_Keycode();

                if (MacInput::KeyCodeMapMacToThane.find(appleKeycode) != MacInput::KeyCodeMapMacToThane.end()) {
                    auto thaneKeycode = MacInput::KeyCodeMapMacToThane[appleKeycode];
                    
                    KeyReleasedEvent event((int)thaneKeycode);
                    m_Data.EventCallback(event);
                }
                break;
            }
            case(NS::EventTypeFlagsChanged): {
                NS::UInteger held = (NS::UInteger)event->kb_ModifierFlags();
                NS::UInteger changed = held ^ s_HeldModifiers;
                s_HeldModifiers = held;

                for (const auto& [flag, key] : s_Modifiers) {
                    if (!(changed & flag))
                        continue;

                    if (held & flag) {
                        KeyPressedEvent pressed((int)key, 0);
                        m_Data.EventCallback(pressed);
                    }
                    else {
                        KeyReleasedEvent released((int)key);
                        m_Data.EventCallback(released);
                    }
                }
                break;
            }
            default: {
                break;
            }
        }
        return event;
    }

    void MacWindow::CreateWindow_Int() {
        CGRect frame = (CGRect){ 
            s_StartPosition,
            {(double)m_Data.width, (double)m_Data.height} 
        };
        m_Window = NS::Window::alloc()->init(
            frame,      // Size
            NS::WindowStyleMaskClosable|NS::WindowStyleMaskTitled|NS::WindowStyleMaskResizable|NS::WindowStyleMaskMiniaturizable, // Flags
            NS::BackingStoreBuffered, // (Only option): The window renders all drawing into a display buffer and then flushes it to the screen.
            false ); // Do not defer creation

        if (m_Window == nullptr) {
            LOG_ERR("[MacOS] Could not create window!\n");
            return;
        }

        m_Context = CreateRef<MetalContext>(m_Window);
        
        MTL::Device* _pDevice = MTL::CreateSystemDefaultDevice();
        
        // Create a view from the device to draw to
        MTK::View* view = MTK::View::alloc()->init( frame, _pDevice );

        // Application::Run drives frames
        view->setPaused( true );
        view->setEnableSetNeedsDisplay( false );
        view->setDepthStencilPixelFormat( MetalRendererAPI::DepthFormat );

        // Frame capture copies out of the drawable
        if (FrameCapture::IsEnabled())
            view->setFramebufferOnly( false );

        // Set the view as the main window content
        m_Window->setContentView( view );

        // AppKit frees a window on close by default; the engine still draws the rest of that frame
        m_Window->setReleasedWhenClosed( false );
        m_Window->setAcceptsMouseMovedEvents( true );

        m_Context->Init();
        
        // Do all window metadata setup here - there is probably more than title
        m_Window->setTitle( NS::String::string( m_Data.title.c_str(), NS::StringEncoding::UTF8StringEncoding ) );

        // Even at the back, it would cover another app's fullscreen space
        if (OpensInBackground())
            return;

        // Show the window as the applications main screen
        m_Window->makeKey();
        m_Window->orderFrontRegardless();
    }

    MacWindow::MacWindow(WindowInfo info) {
        m_Data = MacData();
        m_Data.width = info.Width;
        m_Data.height = info.Height;
        m_Data.title = info.Title;
        SetEventCallback(info.EventCallback);

        // Create the autorelease pool
        m_Pool = m_Pool ? m_Pool : NS::AutoreleasePool::alloc()->init();
        if (m_Pool == nullptr) {
            LOG_ERR("[MacOS] Could not create autorelease pool!\n");
        }

        // Create the application
        m_Application = NS::Application::sharedApplication();

        // Set this as the main notification center observer
        this->m_pNotificationCenter = NS::NotificationCenter::defaultCenter();
        m_Observer = this->m_pNotificationCenter->addObserver(this, nullptr, nullptr);

        // Setup some application parameters
        if (OpensInBackground()) {
            m_Application->setActivationPolicy(NS::ActivationPolicyAccessory);
        }
        else {
            m_Application->setActivationPolicy(NS::ActivationPolicyRegular);
            m_Application->activateIgnoringOtherApps(true);
        }

        // When application does run, we immediately stop it
        // This is a hack to get all of the benefits of the default
        // App delegate but we have our own event loop
        CreateAppMenu_Int();
        m_Application->finishLaunching();

        CreateWindow_Int();
        m_Gamepads = CreateScope<MacGamepads>();
        m_HidGamepads = CreateScope<MacHidGamepads>();

        if (!info.Decorated)
            SetDecorated(false);
        if (info.Floating)
            SetFloating(true);
        if (info.Transparent)
            SetTransparentFramebuffer(true);
        if (info.MousePassthrough)
            SetPassthrough(true);
    }

    void MacWindow::CreateAppMenu_Int() {
        auto str = [](const char* s) { return NS::String::string(s, NS::UTF8StringEncoding); };
        NS::String* appName = NS::RunningApplication::currentApplication()->localizedName();

        NS::Menu* mainMenu = NS::Menu::alloc()->init();

        NS::Menu* appMenu = NS::Menu::alloc()->initWithTitle(appName);
        appMenu->addItemWithTitle(str("Hide ")->stringByAppendingString(appName), sel_registerName("hide:"), str("h"));

        NS::MenuItem* hideOthers = appMenu->addItemWithTitle(str("Hide Others"), sel_registerName("hideOtherApplications:"), str("h"));
        hideOthers->setKeyEquivalentModifierMask(NS::EventModifierFlagCommand | NS::EventModifierFlagOption);

        appMenu->addItemWithTitle(str("Show All"), sel_registerName("unhideAllApplications:"), str(""));
        appMenu->addItem(NS::MenuItem::separatorItem());

        SEL quit = NS::MenuItem::registerActionCallback("thaneQuit", [](void*, SEL, const NS::Object*) {
            WindowCloseEvent event;
            m_Data.EventCallback(event);
        });
        appMenu->addItemWithTitle(str("Quit ")->stringByAppendingString(appName), quit, str("q"));

        NS::MenuItem* appMenuItem = NS::MenuItem::alloc()->init();
        appMenuItem->setSubmenu(appMenu);
        mainMenu->addItem(appMenuItem);

        NS::Menu* windowMenu = NS::Menu::alloc()->initWithTitle(str("Window"));
        windowMenu->addItemWithTitle(str("Minimize"), sel_registerName("performMiniaturize:"), str("m"));
        windowMenu->addItemWithTitle(str("Zoom"), sel_registerName("performZoom:"), str(""));

        NS::MenuItem* fullscreen = windowMenu->addItemWithTitle(str("Toggle Full Screen"), sel_registerName("toggleFullScreen:"), str("f"));
        fullscreen->setKeyEquivalentModifierMask(NS::EventModifierFlagCommand | NS::EventModifierFlagControl);

        NS::MenuItem* windowMenuItem = NS::MenuItem::alloc()->init();
        windowMenuItem->setSubmenu(windowMenu);
        mainMenu->addItem(windowMenuItem);

        m_Application->setMainMenu(mainMenu);

        appMenuItem->release();
        windowMenuItem->release();
        appMenu->release();
        windowMenu->release();
        mainMenu->release();
    }

    void MacWindow::WindowDidCreateCB (NS::Window* window) {
        m_Window = window;
    }

    MacWindow::~MacWindow() {
        m_pNotificationCenter->removeObserver(m_Observer, nullptr, nullptr);
        m_Observer->release();

        if (m_Window) {
            m_Window->close();
            m_Window->release();
        }

        if (m_Pool) {
            m_Pool->release();
        }
    }

    void MacWindow::HandleError() {
        // Fill in with your error handling code
    }

    std::chrono::steady_clock::time_point currentFrameTime;
    std::chrono::steady_clock::time_point lastFrameTime;
    size_t capturesLeft = 5;
    void MacWindow::OnUpdate() {
        // Apply any resize that was deferred from the notification callback.
        // The notification fires mid-frame; Metal resource allocation must
        // only happen between frames, so we do it here at frame start.
        if (m_HasPendingResize) {
            m_HasPendingResize = false;
            m_Data.width  = m_PendingWidth;
            m_Data.height = m_PendingHeight;
            WindowResizeEvent event({ m_Data.width, m_Data.height });
            m_Data.EventCallback(event);
        }

        m_Data.wasMinimized = false;

        // While minimized nothing renders, so block on events instead of spinning
        NS::Date* waitUntil = m_Data.minimized ? NS::Date::dateWithTimeIntervalSinceNow(0.1) : nullptr;

        NS::String* runLoopMode = NS::String::string("kCFRunLoopDefaultMode", NS::StringEncoding::UTF8StringEncoding);
        bool forwardedAny = false;
        while (NS::Event* evt = m_Application->nextEventMatchingMask(
            NS::EventMaskAny,
            waitUntil,
            runLoopMode,
            true
        )) {
            waitUntil = nullptr;

            // Handle event in Thane, if return is null do not pass back to Apple
            if (HandleEvent_Int(evt)) {
                m_Application->sendEvent( evt );
                forwardedAny = true;
            }
        }
        if (forwardedAny) {
            m_Application->updateWindows();
        }

        m_Gamepads->SendInputs(m_Data.EventCallback);
        m_HidGamepads->SendInputs(m_Data.EventCallback);

        // Fill in with your window update code
        m_Context->SwapBuffers();

        currentFrameTime = std::chrono::steady_clock::now();
        if (lastFrameTime == std::chrono::steady_clock::time_point()) {
            lastFrameTime = currentFrameTime;
        }
        float diff = std::chrono::duration<float>(currentFrameTime - lastFrameTime).count();
        lastFrameTime = currentFrameTime;

        m_FrameTime = diff;

        #if THN_PROFILE
        if (m_CaptureManager && m_CaptureManager->isCapturing()) {
            capturesLeft--;
            if (capturesLeft == 0) {
                EndCapture();
                capturesLeft = 100;
                abort();
            }
        }
        #endif

        // Drawables, command buffers and events are autoreleased: drain them every frame
        m_Pool->release();
        m_Pool = NS::AutoreleasePool::alloc()->init();
        MetalRendererAPI::InvalidateMainRenderPass();
    }

    float MacWindow::GetTime() {
        return m_FrameTime;
    }

    uint32 MacWindow::GetWidth() const {
        return m_Data.width;
    }

    uint32 MacWindow::GetHeight() const {
        return m_Data.height;
    }

    void MacWindow::SetWindowSize(uint32 width, uint32 height) {
        m_Data.width = width;
        m_Data.height = height;

        m_Window->setContentSize({ (double)width, (double)height });
    }

    void MacWindow::SetResizeable(bool resizeable) {
        m_Data.resizable = resizeable;

        NS::WindowStyleMask mask = m_Window->styleMask();
        if (resizeable)
            mask |= NS::WindowStyleMaskResizable;
        else
            mask &= ~NS::WindowStyleMaskResizable;

        m_Window->setStyleMask(mask);
    }

    void MacWindow::SetIcon(const std::vector<uint8_t>& imageFile) {
        NS::Data* data = NS::Data::alloc()->init(imageFile.data(), imageFile.size());
        NS::Image* icon = NS::Image::alloc()->initWithData(data);
        data->release();

        if (!icon) {
            LOG_ERR("[MacOS] The icon isn't a picture\n");
            return;
        }

        m_Application->setApplicationIconImage(icon);
        icon->release();
    }

    void MacWindow::MaximizeWindow() {
        if (!m_Window->isZoomed())
            m_Window->zoom(nullptr);
    }

    void MacWindow::RestoreWindow() {
        if (m_Window->isMiniaturized())
            m_Window->deminiaturize(nullptr);
        else if (m_Window->isZoomed())
            m_Window->zoom(nullptr);
    }

    void MacWindow::MinimizeWindow() {
        m_Window->miniaturize(nullptr);
    }

    Vec2u MacWindow::GetMaxWindowSize() {
        NS::Screen* screen = m_Window->screen();
        if (!screen)
            screen = NS::Screen::mainScreen();

        NS::Rect area = screen->visibleFrame();
        return Vec2u((uint32_t)area.size.width, (uint32_t)area.size.height);
    }

    void MacWindow::SetPassthrough(bool enabled) {
        m_Data.mousePassthrough = enabled;
        m_Window->setIgnoresMouseEvents(enabled);
    }

    void MacWindow::SetFloating(bool enabled) {
        constexpr NS::Integer NormalWindowLevel = 0;
        constexpr NS::Integer FloatingWindowLevel = 3;

        m_Data.floating = enabled;
        m_Window->setLevel(enabled ? FloatingWindowLevel : NormalWindowLevel);
    }

    void MacWindow::SetTransparentFramebuffer(bool enabled) {
        m_Data.transparent = enabled;

        m_Window->setOpaque(!enabled);
        m_Window->setBackgroundColor(enabled ? NS::Color::clearColor() : NS::Color::windowBackgroundColor());

        MTK::View* view = (MTK::View*)m_Window->contentView();
        if (view)
            view->metalLayer()->setOpaque(!enabled);
    }

    void MacWindow::SetDecorated(bool enabled) {
        m_Data.decorated = enabled;

        NS::WindowStyleMask mask = NS::WindowStyleMaskBorderless;
        if (enabled)
            mask = NS::WindowStyleMaskTitled | NS::WindowStyleMaskClosable | NS::WindowStyleMaskMiniaturizable;
        if (m_Data.resizable)
            mask |= NS::WindowStyleMaskResizable;

        m_Window->setStyleMask(mask);
    }

    void MacWindow::SetVSync(bool enabled) {
        m_Data.vsync = enabled;

        MTK::View* view = (MTK::View*)m_Window->contentView();
        if (view)
            view->metalLayer()->setDisplaySyncEnabled(enabled);
    }

    bool MacWindow::IsVSync() const {
        return m_Data.vsync;
    }

    float MacWindow::GetRefreshInterval() const {
        NS::Screen* screen = m_Window->screen();
        return screen ? (float)screen->minimumRefreshInterval() : 0.0f;
    }

    void* MacWindow::GetNativeWindow() {
        return m_Window;
    }

    void MacWindow::EnableConsole() {
    }

    void MacWindow::DisableConsole() {
    }

    void MacWindow::ShutDown() {
        // Fill in with your shutdown code
    }

    void MacWindow::ToggleFullscreen() {
        if (OpensInBackground()) {
            LOG_WRN("[MacOS] Fullscreen would show the window, ignored in the background\n");
            return;
        }

        m_Window->toggleFullScreen(nullptr);
    }

    uint32* MacWindow::GetWidthPtr() const {
        return &m_Data.width;
    }

    uint32* MacWindow::GetHeightPtr() const {
        return &m_Data.height;
    }


    void MacWindow::StartCapture() {
        #if THN_PROFILE
        if (m_CaptureManager == nullptr) {
            LOG_INF("[MacWindow][StartMetalCapture] Creating capture manager\n");
            m_CaptureManager = MTL::CaptureManager::sharedCaptureManager();
        }
        if (!m_CaptureManager->supportsDestination(MTL::CaptureDestinationGPUTraceDocument)) {
            LOG_WRN("[MacWindow][StartMetalCapture] GPU Tracing is unavailable!\n");
            return;
        }

        NS::URL* destination = NS::URL::fileURLWithPath(NS::String::string(s_GPUTracePath, NS::StringEncoding::UTF8StringEncoding));
        MTL::CaptureDescriptor* descriptor = MTL::CaptureDescriptor::alloc()->init();
        descriptor->setCaptureObject(MetalRendererAPI::GetDevice());
        descriptor->setDestination(MTL::CaptureDestinationGPUTraceDocument);
        descriptor->setOutputURL(destination);

        NS::Error* error = nullptr;

        LOG_INF("[MacWindow][StartMetalCapture] Starting capture to %s..\n", descriptor->outputURL()->fileSystemRepresentation());
        m_CaptureManager->startCapture(descriptor, &error);

        if (error) {
			LOG_ERR("[MacWindow][StartMetalCapture] Failed to start metal capture: %s\n", error->localizedDescription()->utf8String());
			abort();
		}

        LOG_INF("[MacWindow][StartMetalCapture] Capture started\n");
        #else
        {
            LOG_DBG("[MacWindow][StartMetalCapture] Profiling is disabled\n");
        }
        #endif
    }
    void MacWindow::EndCapture() {
        #if THN_PROFILE
        LOG_INF("[MacWindow][EndMetalCapture] Ending capture..\n");

        m_CaptureManager->stopCapture();
        #endif
    }

    /**
     *      MAC INPUT BEGINS
     */

    
    bool MacInput::IsKeyPressedAsyncInt(KeyCode key) { 
        return Input::IsKeyPressedInt(key); 
    }
    bool MacInput::IsMouseButtonPressedAsyncInt(MouseCode key) { 
        return Input::IsMouseButtonPressedInt(key);
    }
    Vec2f MacInput::GetMousePosInt() { 
        return s_CurrentMouseLocation;
    }
    void  MacInput::SetMousePosInt(Vec2f newPos) {
        
    }

} // namespace Thane

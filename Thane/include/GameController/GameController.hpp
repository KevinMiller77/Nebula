#pragma once

#include <Foundation/Foundation.hpp>
#include <AppKit/AppKitPrivate.hpp>

_NS_EXTERN NS::String* const GCInputDualShockTouchpadButton;

namespace GC::Private::Class {
    _APPKIT_PRIVATE_DEF_CLS( GCController );
}

namespace GC::Private::Selector {
    _APPKIT_PRIVATE_DEF_SEL( controllers, "controllers" );
    _APPKIT_PRIVATE_DEF_SEL( setShouldMonitorBackgroundEvents, "setShouldMonitorBackgroundEvents:" );
    _APPKIT_PRIVATE_DEF_SEL( productCategory, "productCategory" );
    _APPKIT_PRIVATE_DEF_SEL( extendedGamepad, "extendedGamepad" );
    _APPKIT_PRIVATE_DEF_SEL( dpad, "dpad" );
    _APPKIT_PRIVATE_DEF_SEL( leftThumbstick, "leftThumbstick" );
    _APPKIT_PRIVATE_DEF_SEL( rightThumbstick, "rightThumbstick" );
    _APPKIT_PRIVATE_DEF_SEL( buttons, "buttons" );
    _APPKIT_PRIVATE_DEF_SEL( buttonA, "buttonA" );
    _APPKIT_PRIVATE_DEF_SEL( buttonB, "buttonB" );
    _APPKIT_PRIVATE_DEF_SEL( buttonX, "buttonX" );
    _APPKIT_PRIVATE_DEF_SEL( buttonY, "buttonY" );
    _APPKIT_PRIVATE_DEF_SEL( buttonMenu, "buttonMenu" );
    _APPKIT_PRIVATE_DEF_SEL( buttonOptions, "buttonOptions" );
    _APPKIT_PRIVATE_DEF_SEL( leftShoulder, "leftShoulder" );
    _APPKIT_PRIVATE_DEF_SEL( rightShoulder, "rightShoulder" );
    _APPKIT_PRIVATE_DEF_SEL( leftTrigger, "leftTrigger" );
    _APPKIT_PRIVATE_DEF_SEL( rightTrigger, "rightTrigger" );
    _APPKIT_PRIVATE_DEF_SEL( leftThumbstickButton, "leftThumbstickButton" );
    _APPKIT_PRIVATE_DEF_SEL( rightThumbstickButton, "rightThumbstickButton" );
    _APPKIT_PRIVATE_DEF_SEL( xAxis, "xAxis" );
    _APPKIT_PRIVATE_DEF_SEL( yAxis, "yAxis" );
    _APPKIT_PRIVATE_DEF_SEL( value, "value" );
    _APPKIT_PRIVATE_DEF_SEL( setValueChangedHandler, "setValueChangedHandler:" );
}

namespace GC {
    class ButtonInput : public NS::Referencing<ButtonInput> {
    public:
        using ValueChangedHandler = void (^)(ButtonInput*, float value, bool pressed);

        float value() const;
        void setValueChangedHandler(ValueChangedHandler handler);
    };

    class AxisInput : public NS::Referencing<AxisInput> {
    public:
        float value() const;
    };

    class DirectionPad : public NS::Referencing<DirectionPad> {
    public:
        using ValueChangedHandler = void (^)(DirectionPad*, float x, float y);

        AxisInput* xAxis() const;
        AxisInput* yAxis() const;
        void setValueChangedHandler(ValueChangedHandler handler);
    };

    class ExtendedGamepad : public NS::Referencing<ExtendedGamepad> {
    public:
        DirectionPad* dpad() const;
        DirectionPad* leftThumbstick() const;
        DirectionPad* rightThumbstick() const;
        NS::Dictionary* buttons() const;
        ButtonInput* buttonA() const;
        ButtonInput* buttonB() const;
        ButtonInput* buttonX() const;
        ButtonInput* buttonY() const;
        ButtonInput* buttonMenu() const;
        ButtonInput* buttonOptions() const;
        ButtonInput* leftShoulder() const;
        ButtonInput* rightShoulder() const;
        ButtonInput* leftTrigger() const;
        ButtonInput* rightTrigger() const;
        ButtonInput* leftThumbstickButton() const;
        ButtonInput* rightThumbstickButton() const;
    };

    class Controller : public NS::Referencing<Controller> {
    public:
        static NS::Array* controllers();
        static void setShouldMonitorBackgroundEvents(bool enabled);
        NS::String* productCategory() const;
        ExtendedGamepad* extendedGamepad() const;
    };
}

_NS_INLINE NS::Array* GC::Controller::controllers() {
    return _OBJ_C_SEND_S( NS::Array*, GCController, controllers );
}

_NS_INLINE void GC::Controller::setShouldMonitorBackgroundEvents(bool enabled) {
    return _OBJ_C_SEND_S_V( void, GCController, setShouldMonitorBackgroundEvents, enabled );
}

_NS_INLINE NS::String* GC::Controller::productCategory() const {
    return _OBJ_C_SEND( NS::String*, this, productCategory );
}

_NS_INLINE GC::ExtendedGamepad* GC::Controller::extendedGamepad() const {
    return _OBJ_C_SEND( GC::ExtendedGamepad*, this, extendedGamepad );
}

_NS_INLINE GC::DirectionPad* GC::ExtendedGamepad::dpad() const {
    return _OBJ_C_SEND( GC::DirectionPad*, this, dpad );
}

_NS_INLINE GC::DirectionPad* GC::ExtendedGamepad::leftThumbstick() const {
    return _OBJ_C_SEND( GC::DirectionPad*, this, leftThumbstick );
}

_NS_INLINE GC::DirectionPad* GC::ExtendedGamepad::rightThumbstick() const {
    return _OBJ_C_SEND( GC::DirectionPad*, this, rightThumbstick );
}

_NS_INLINE NS::Dictionary* GC::ExtendedGamepad::buttons() const {
    return _OBJ_C_SEND( NS::Dictionary*, this, buttons );
}

_NS_INLINE GC::ButtonInput* GC::ExtendedGamepad::buttonA() const {
    return _OBJ_C_SEND( GC::ButtonInput*, this, buttonA );
}

_NS_INLINE GC::ButtonInput* GC::ExtendedGamepad::buttonB() const {
    return _OBJ_C_SEND( GC::ButtonInput*, this, buttonB );
}

_NS_INLINE GC::ButtonInput* GC::ExtendedGamepad::buttonX() const {
    return _OBJ_C_SEND( GC::ButtonInput*, this, buttonX );
}

_NS_INLINE GC::ButtonInput* GC::ExtendedGamepad::buttonY() const {
    return _OBJ_C_SEND( GC::ButtonInput*, this, buttonY );
}

_NS_INLINE GC::ButtonInput* GC::ExtendedGamepad::buttonMenu() const {
    return _OBJ_C_SEND( GC::ButtonInput*, this, buttonMenu );
}

_NS_INLINE GC::ButtonInput* GC::ExtendedGamepad::buttonOptions() const {
    return _OBJ_C_SEND( GC::ButtonInput*, this, buttonOptions );
}

_NS_INLINE GC::ButtonInput* GC::ExtendedGamepad::leftShoulder() const {
    return _OBJ_C_SEND( GC::ButtonInput*, this, leftShoulder );
}

_NS_INLINE GC::ButtonInput* GC::ExtendedGamepad::rightShoulder() const {
    return _OBJ_C_SEND( GC::ButtonInput*, this, rightShoulder );
}

_NS_INLINE GC::ButtonInput* GC::ExtendedGamepad::leftTrigger() const {
    return _OBJ_C_SEND( GC::ButtonInput*, this, leftTrigger );
}

_NS_INLINE GC::ButtonInput* GC::ExtendedGamepad::rightTrigger() const {
    return _OBJ_C_SEND( GC::ButtonInput*, this, rightTrigger );
}

_NS_INLINE GC::ButtonInput* GC::ExtendedGamepad::leftThumbstickButton() const {
    return _OBJ_C_SEND( GC::ButtonInput*, this, leftThumbstickButton );
}

_NS_INLINE GC::ButtonInput* GC::ExtendedGamepad::rightThumbstickButton() const {
    return _OBJ_C_SEND( GC::ButtonInput*, this, rightThumbstickButton );
}

_NS_INLINE GC::AxisInput* GC::DirectionPad::xAxis() const {
    return _OBJ_C_SEND( GC::AxisInput*, this, xAxis );
}

_NS_INLINE GC::AxisInput* GC::DirectionPad::yAxis() const {
    return _OBJ_C_SEND( GC::AxisInput*, this, yAxis );
}

_NS_INLINE float GC::AxisInput::value() const {
    return _OBJ_C_SEND( float, this, value );
}

_NS_INLINE float GC::ButtonInput::value() const {
    return _OBJ_C_SEND( float, this, value );
}

_NS_INLINE void GC::DirectionPad::setValueChangedHandler(ValueChangedHandler handler) {
    return _OBJ_C_SEND_V( void, this, setValueChangedHandler, handler );
}

_NS_INLINE void GC::ButtonInput::setValueChangedHandler(ValueChangedHandler handler) {
    return _OBJ_C_SEND_V( void, this, setValueChangedHandler, handler );
}

#pragma once

#include <Foundation/NSObject.hpp>
#include <Foundation/NSPrivate.hpp>
#include "AppKitPrivate.hpp"

namespace NS::Private::Class {
	_APPKIT_PRIVATE_DEF_CLS( NSScreen );
}

namespace NS::Private::Selector {
	_APPKIT_PRIVATE_DEF_SEL(
		ns_screen_mainScreen,
		"mainScreen"
	);
	_APPKIT_PRIVATE_DEF_SEL(
		ns_screen_frame,
		"frame"
	);
	_APPKIT_PRIVATE_DEF_SEL(
		ns_screen_visibleFrame,
		"visibleFrame"
	);
	_APPKIT_PRIVATE_DEF_SEL(
		ns_screen_backingScaleFactor,
		"backingScaleFactor"
	);
	_APPKIT_PRIVATE_DEF_SEL(
		ns_screen_minimumRefreshInterval,
		"minimumRefreshInterval"
	);
}

namespace NS
{
	class Screen : public NS::Referencing< Screen >
	{
		public:
			static Screen*	mainScreen();

			NS::Rect		frame();
			NS::Rect		visibleFrame();
			CGFloat			backingScaleFactor();
			NS::TimeInterval	minimumRefreshInterval();
	};
}

_NS_INLINE NS::Screen* NS::Screen::mainScreen()
{
	return _OBJ_C_SEND_S( NS::Screen*, NSScreen, ns_screen_mainScreen );
}

_NS_INLINE NS::Rect NS::Screen::frame()
{
	return _OBJ_C_SEND( NS::Rect, this, ns_screen_frame );
}

_NS_INLINE NS::Rect NS::Screen::visibleFrame()
{
	return _OBJ_C_SEND( NS::Rect, this, ns_screen_visibleFrame );
}

_NS_INLINE CGFloat NS::Screen::backingScaleFactor()
{
	return _OBJ_C_SEND( CGFloat, this, ns_screen_backingScaleFactor );
}

_NS_INLINE NS::TimeInterval NS::Screen::minimumRefreshInterval()
{
	return _OBJ_C_SEND( NS::TimeInterval, this, ns_screen_minimumRefreshInterval );
}

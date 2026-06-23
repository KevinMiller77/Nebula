#pragma once

#include <Foundation/NSObject.hpp>
#include <Foundation/NSPrivate.hpp>
#include "AppKitPrivate.hpp"

namespace NS::Private::Class {
	_APPKIT_PRIVATE_DEF_CLS( NSColor );
}

namespace NS::Private::Selector {
	_APPKIT_PRIVATE_DEF_SEL(
		ns_color_clearColor,
		"clearColor"
	);
	_APPKIT_PRIVATE_DEF_SEL(
		ns_color_windowBackgroundColor,
		"windowBackgroundColor"
	);
}

namespace NS
{
	class Color : public NS::Referencing< Color >
	{
		public:
			static Color*	clearColor();
			static Color*	windowBackgroundColor();
	};
}

_NS_INLINE NS::Color* NS::Color::clearColor()
{
	return _OBJ_C_SEND_S( NS::Color*, NSColor, ns_color_clearColor );
}

_NS_INLINE NS::Color* NS::Color::windowBackgroundColor()
{
	return _OBJ_C_SEND_S( NS::Color*, NSColor, ns_color_windowBackgroundColor );
}

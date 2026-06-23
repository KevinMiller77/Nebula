#pragma once

#include <Foundation/NSObject.hpp>
#include <Foundation/NSPrivate.hpp>
#include <Foundation/NSString.hpp>
#include "AppKitPrivate.hpp"

namespace NS::Private::Class {
	_APPKIT_PRIVATE_DEF_CLS( NSImage );
}

namespace NS::Private::Selector {
	_APPKIT_PRIVATE_DEF_SEL(
		ns_image_initWithContentsOfFile_,
		"initWithContentsOfFile:"
	);
}

namespace NS
{
	class Image : public NS::Referencing< Image >
	{
		public:
			static Image*	alloc();
			Image*			initWithContentsOfFile( const String* pPath );
	};
}

_NS_INLINE NS::Image* NS::Image::alloc()
{
	return _OBJ_C_ALLOC_NAME( NS::Image, NSImage );
}

_NS_INLINE NS::Image* NS::Image::initWithContentsOfFile( const String* pPath )
{
	return _OBJ_C_SEND_V( NS::Image*, this, ns_image_initWithContentsOfFile_, pPath );
}

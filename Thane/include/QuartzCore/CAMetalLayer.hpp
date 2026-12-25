#pragma once

#include "CADefines.hpp"
#include "CAPrivate.hpp"

#include <Foundation/NSObject.hpp>

namespace CA {
    class MetalLayer : public NS::Referencing<MetalLayer> {
    public:
        bool displaySyncEnabled() const;
        void setDisplaySyncEnabled(bool enabled);
        void setOpaque(bool opaque);
        NS::UInteger maximumDrawableCount() const;
    };
}

_CA_INLINE bool CA::MetalLayer::displaySyncEnabled() const
{
    return NS::Object::sendMessage<bool>(this, _CA_PRIVATE_SEL(displaySyncEnabled));
}

_CA_INLINE void CA::MetalLayer::setDisplaySyncEnabled(bool enabled)
{
    NS::Object::sendMessage<void>(this, _CA_PRIVATE_SEL(setDisplaySyncEnabled_), enabled);
}

_CA_INLINE void CA::MetalLayer::setOpaque(bool opaque)
{
    NS::Object::sendMessage<void>(this, _CA_PRIVATE_SEL(setOpaque_), opaque);
}

_CA_INLINE NS::UInteger CA::MetalLayer::maximumDrawableCount() const
{
    return NS::Object::sendMessage<NS::UInteger>(this, _CA_PRIVATE_SEL(maximumDrawableCount));
}

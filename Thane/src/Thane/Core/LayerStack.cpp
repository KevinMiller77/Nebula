#include "LayerStack.h"

#include <Utils/UniqueName.h>

namespace Thane {
    static constexpr char s_DefaultLayerName[] = "Layer";

    void LayerStack::MakeNameUnique(Layer& layer) const
    {
        UniqueName unique(layer.GetName(), s_DefaultLayerName);
        for (const Ref<Layer>& other : layers)
            unique.Avoid(other->GetName());

        layer.SetName(unique.Get());
    }

    LayerStack::~LayerStack()
    {
        Clear();
    }

    void LayerStack::Clear()
    {
        while (layerInsertIndex > 0)
            PopLayer(layers[layerInsertIndex - 1]);

        while (!layers.empty())
            PopOverlay(layers.back());
    }

    void LayerStack::PushLayer(Ref<Layer> layer)
    {
        MakeNameUnique(*layer);
        layers.emplace(layers.begin() + layerInsertIndex, layer);
        layerInsertIndex++;
    }

    void LayerStack::PushOverlay(Ref<Layer> overlay)
    {
        MakeNameUnique(*overlay);
        layers.emplace_back(overlay);
    }

    void LayerStack::PopLayer(Ref<Layer> layer)
    {
        auto it = std::find(layers.begin(), layers.begin() + layerInsertIndex, layer);
        if (it != layers.begin() + layerInsertIndex)
        {
            layer->OnDetach();
            layers.erase(it);
            layerInsertIndex--;
        }
    }

    void LayerStack::PopOverlay(Ref<Layer> overlay)
    {
        auto it = std::find(layers.begin() + layerInsertIndex, layers.end(), overlay);
        if (it != layers.end())
        {
            overlay->OnDetach();
            layers.erase(it);
        }
    }
}
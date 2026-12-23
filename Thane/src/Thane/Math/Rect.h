#pragma once

namespace Thane {
    struct Recti {
        int Left = 0, Bottom = 0;
        int Width = 0, Height = 0;

        bool operator==(const Recti& other) const { return Left == other.Left && Bottom == other.Bottom && Width == other.Width && Height == other.Height; }
    };
}

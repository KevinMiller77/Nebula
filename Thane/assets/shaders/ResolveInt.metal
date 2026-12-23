#include <metal_stdlib>
using namespace metal;

kernel void resolveSample0(texture2d_ms<int, access::read> src [[texture(0)]],
                           texture2d<int, access::write> dst [[texture(1)]],
                           uint2 gid [[thread_position_in_grid]]) {
    if (gid.x >= dst.get_width() || gid.y >= dst.get_height())
        return;

    dst.write(src.read(gid, 0), gid);
}

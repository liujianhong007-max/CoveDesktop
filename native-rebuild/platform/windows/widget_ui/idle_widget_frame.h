#pragma once

#include "platform/windows/widget_ui/layered_surface.h"
#include <compressapi.h>
#include <cstring>
#include <memory>
#include <new>

namespace lume::platform::windows {

// UpdateLayeredWindow owns the visible copy. Snapshots and fades can read the
// previous pixels once drawing stops. Keep the exact premultiplied BGRA bytes.
class IdleWidgetFrame final {
public:
    bool Pack(LayeredSurface& frame) noexcept {
        const SIZE_T bytes=SIZE_T(frame.Width())*frame.Height()*sizeof(UINT32);
        if (!frame.Pixels() || bytes < 256*1024) return false;
        // Skip incompressible images and keep the original on any failure.
        const SIZE_T capacity=bytes/2;
        std::unique_ptr<BYTE[]> scratch(new(std::nothrow) BYTE[capacity]);
        COMPRESSOR_HANDLE codec{};
        if (!scratch || !CreateCompressor(COMPRESS_ALGORITHM_XPRESS,nullptr,&codec)) return false;
        SIZE_T used=0;
        const BOOL ok=Compress(codec,frame.Pixels(),bytes,scratch.get(),capacity,&used);
        CloseCompressor(codec);
        if (!ok || !used || used>capacity) return false;
        std::unique_ptr<BYTE[]> packed(new(std::nothrow) BYTE[used]);
        if (!packed) return false;
        std::memcpy(packed.get(),scratch.get(),used);
        data_=std::move(packed);
        length_=used;
        width_=frame.Width();
        height_=frame.Height();
        frame.Release();
        return true;
    }

    bool Restore(LayeredSurface& frame) noexcept {
        if (frame.Pixels() || !data_) return false;
        DECOMPRESSOR_HANDLE codec{};
        if (!CreateDecompressor(COMPRESS_ALGORITHM_XPRESS,nullptr,&codec)) return false;
        const SIZE_T bytes=SIZE_T(width_)*height_*sizeof(UINT32);
        SIZE_T written=0;
        const bool ok=frame.EnsureSize(width_,height_) &&
            Decompress(codec,data_.get(),length_,frame.Pixels(),bytes,&written) && written==bytes;
        CloseDecompressor(codec);
        if (ok) Reset();
        else frame.Release();
        return ok;
    }

    bool Packed() const noexcept { return data_ != nullptr; }
    void Reset() noexcept { data_.reset(); }
private:
    std::unique_ptr<BYTE[]> data_;
    SIZE_T length_=0;
    unsigned width_=0, height_=0;
};

}  // namespace lume::platform::windows

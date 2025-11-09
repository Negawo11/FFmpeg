#pragma once

#include <cstdint>
#include <vector>
#include <string>

#if defined(_WIN32)
#  ifdef SUUQE_BUILD
#    define SUUQE_API __declspec(dllexport)
#  else
#    define SUUQE_API __declspec(dllimport)
#  endif
#else
#  define SUUQE_API __attribute__((visibility("default")))
#endif

namespace suuqe {

struct Frame {
    std::vector<uint8_t> data; // packed RGB24
    int width = 0;
    int height = 0;
    int linesize = 0; // bytes per row
    bool is_keyframe = false;
    int64_t pts = 0;
};

// C-style callback: return true to continue, false to stop processing
using FrameCallback = bool(*)(void* context, Frame* frame);

class SUUQE_API Decoder {
public:
    // path: path to container file to decode
    explicit Decoder(const std::string& path);
    ~Decoder();

    // Run the decoder. Calls `callback(context, &frame)` for each decoded frame.
    // If the callback returns false, processing stops early and run() returns false.
    // Returns true on normal completion, false if stopped early or on error.
    bool run(FrameCallback callback, void* context);

private:
    struct Impl;
    Impl* impl_ = nullptr;
};

} // namespace suuqe

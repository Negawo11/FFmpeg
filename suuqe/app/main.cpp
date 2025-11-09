#include "suuqe/decoder.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <sys/stat.h>
#include <sys/types.h>

extern "C" {
#include <jpeglib.h>
}

using namespace suuqe;

struct AppContext {
    std::string out_dir;
    long counter = 0;
};

static bool write_jpeg(const std::string& path, Frame* frame) {
    FILE* outfile = fopen(path.c_str(), "wb");
    if (!outfile) return false;

    jpeg_compress_struct cinfo;
    jpeg_error_mgr jerr;
    cinfo.err = jpeg_std_error(&jerr);
    jpeg_create_compress(&cinfo);
    jpeg_stdio_dest(&cinfo, outfile);

    cinfo.image_width = frame->width;
    cinfo.image_height = frame->height;
    cinfo.input_components = 3;
    cinfo.in_color_space = JCS_RGB;

    jpeg_set_defaults(&cinfo);
    jpeg_set_quality(&cinfo, 90, TRUE);
    jpeg_start_compress(&cinfo, TRUE);

    JSAMPROW row_pointer[1];
    const uint8_t* data = frame->data.data();
    int linesize = frame->linesize;
    while (cinfo.next_scanline < cinfo.image_height) {
        row_pointer[0] = const_cast<JSAMPLE*>(reinterpret_cast<const JSAMPLE*>(data + cinfo.next_scanline * linesize));
        jpeg_write_scanlines(&cinfo, row_pointer, 1);
    }

    jpeg_finish_compress(&cinfo);
    jpeg_destroy_compress(&cinfo);
    fclose(outfile);
    return true;
}

static bool frame_callback(void* ctx, Frame* frame) {
    AppContext* a = reinterpret_cast<AppContext*>(ctx);
    // Application chooses to only persist keyframes; Decoder still passes both
    if (!frame->is_keyframe) return true; // skip non-keyframes for saving

    std::ostringstream fname;
    fname << a->out_dir << "/frame_" << std::setw(6) << std::setfill('0') << a->counter++ << ".jpg";

    if (!write_jpeg(fname.str(), frame)) {
        std::cerr << "Failed to write JPEG: " << fname.str() << std::endl;
        return false; // stop processing on write failure
    }

    std::cout << "Wrote " << fname.str() << " (pts=" << frame->pts << ")\n";
    return true; // continue
}

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <input-video> <output-dir>\n";
        return 1;
    }

    std::string input = argv[1];
    std::string outdir = argv[2];

    // create output dir if missing
    struct stat st = {0};
    if (stat(outdir.c_str(), &st) == -1) {
        if (mkdir(outdir.c_str(), 0755) != 0) {
            perror("mkdir");
            return 1;
        }
    }

    AppContext ctx;
    ctx.out_dir = outdir;

    Decoder dec(input);
    bool ok = dec.run(frame_callback, &ctx);
    if (!ok) {
        std::cerr << "Decoding stopped or failed" << std::endl;
        return 1;
    }

    std::cout << "Done" << std::endl;
    return 0;
}

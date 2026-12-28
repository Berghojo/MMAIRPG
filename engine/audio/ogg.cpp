#include "engine/audio/ogg.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>

#include "third_party/stb/stb_vorbis_wrap.h"

namespace mm {

bool readOgg(const std::string& path, SoundBuffer& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    const std::vector<char> file{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    int problem = 0;
    const std::unique_ptr<stb_vorbis, void (*)(stb_vorbis*)> vorbis(stb_vorbis_open_memory(reinterpret_cast<const unsigned char*>(file.data()), int(file.size()), &problem, nullptr), stb_vorbis_close);
    if (!vorbis || int(stb_vorbis_get_info(vorbis.get()).sample_rate) != Mixer::RATE) return false;
    out.pcm.resize(stb_vorbis_stream_length_in_samples(vorbis.get()));
    size_t done = 0;
    while (done < out.pcm.size()) {
        short* channel = out.pcm.data() + done;
        const int got = stb_vorbis_get_samples_short(vorbis.get(), 1, &channel, int(out.pcm.size() - done));
        if (got <= 0) break;
        done += size_t(got);
    }
    out.pcm.resize(done);
    return done > 0;
}

}  // namespace mm

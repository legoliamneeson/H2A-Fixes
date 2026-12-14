#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>

// One producer (effect instance), one diagnostic consumer. Preallocate before
// playback. Preserve the source buffers, including Wwise's valid-frame count
// and end state.
struct VoiceTap {
  struct Block {
    uint64_t instance, frame, object;
    unsigned playing;
    unsigned rate, channels, frames;
    float data[2][2048];
  };
  static_assert(std::atomic<unsigned>::is_always_lock_free);
  std::array<Block, 8> queue;
  std::atomic<unsigned> written{0}, read{0}, dropped{0};
  uint64_t frame = 0;
  template <class Buffer>
  bool capture(Buffer &b, uint64_t instance, unsigned rate,
               unsigned playing = 0, uint64_t object = 0) {
    const unsigned n = b.uValidFrames;
    if (!n)
      return true;
    const unsigned channels = b.NumChannels();
    const auto first = frame;
    frame += n;
    const auto w = written.load(std::memory_order_relaxed);
    if (!instance || !rate || !channels || channels > 2 || n > 2048 ||
        n > b.MaxFrames() ||
        w - read.load(std::memory_order_acquire) >= queue.size()) {
      ++dropped;
      return false;
    }
    auto &block = queue[w % queue.size()];
    block.instance = instance;
    block.playing = playing;
    block.object = object;
    block.frame = first;
    block.rate = rate;
    block.channels = channels;
    block.frames = n;
    for (unsigned c = 0; c < channels; ++c) {
      const float *input = b.GetChannel(c);
      if (!input) {
        ++dropped;
        return false;
      }
      std::copy_n(input, n, block.data[c]);
    }
    written.store(w + 1, std::memory_order_release);
    return true;
  }
  template <class Consumer> bool consume(Consumer use) {
    const auto r = read.load(std::memory_order_relaxed);
    if (r == written.load(std::memory_order_acquire))
      return false;
    use(static_cast<const Block &>(queue[r % queue.size()]));
    read.store(r + 1, std::memory_order_release);
    return true;
  }
};

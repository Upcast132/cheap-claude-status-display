#include "framework.h"
#include "jpegcheck.h"
#include <cstddef>
#include <cstdint>
#include <vector>

struct ByteBuffer {
  const std::vector<std::uint8_t>* bytes;
  std::size_t offset = 0;
};

static int readByte(void* context) {
  auto* buffer = static_cast<ByteBuffer*>(context);
  if (buffer->offset >= buffer->bytes->size()) return -1;
  return (*buffer->bytes)[buffer->offset++];
}

static JpegInfo inspect(const std::vector<std::uint8_t>& bytes) {
  ByteBuffer buffer{&bytes};
  return jpegInspect(readByte, &buffer);
}

static std::vector<std::uint8_t> jpegWithSof(std::uint8_t marker,
                                             int width, int height) {
  return {
    0xff, 0xd8,
    0xff, 0xe0, 0x00, 0x04, 0x12, 0x34,
    0xff, marker, 0x00, 0x08, 0x08,
    static_cast<std::uint8_t>((height >> 8) & 0xff),
    static_cast<std::uint8_t>(height & 0xff),
    static_cast<std::uint8_t>((width >> 8) & 0xff),
    static_cast<std::uint8_t>(width & 0xff),
    0x00
  };
}

int main() {
  JpegInfo baseline = inspect(jpegWithSof(0xc0, 64, 64));
  CHECK(baseline.encoding == JpegEncoding::Baseline);
  CHECK_EQ(baseline.width, 64);
  CHECK_EQ(baseline.height, 64);
  CHECK(jpegFitsDisplay(baseline, 320, 240));

  JpegInfo progressive = inspect(jpegWithSof(0xc2, 540, 534));
  CHECK(progressive.encoding == JpegEncoding::Progressive);
  CHECK_EQ(progressive.width, 540);
  CHECK_EQ(progressive.height, 534);
  CHECK(!jpegFitsDisplay(progressive, 320, 240));

  JpegInfo otherSof = inspect(jpegWithSof(0xc1, 120, 80));
  CHECK(otherSof.encoding == JpegEncoding::Unsupported);
  CHECK(!jpegFitsDisplay(otherSof, 320, 240));

  CHECK(inspect({0x00, 0x11, 0x22}).encoding == JpegEncoding::Invalid);
  CHECK(inspect({0xff, 0xd8, 0xff, 0xe0, 0x00}).encoding ==
        JpegEncoding::Invalid);
  CHECK(inspect(jpegWithSof(0xc0, 0, 64)).encoding == JpegEncoding::Invalid);

  JpegInfo tooWide = inspect(jpegWithSof(0xc0, 321, 100));
  CHECK(tooWide.encoding == JpegEncoding::Baseline);
  CHECK(!jpegFitsDisplay(tooWide, 320, 240));
  JpegInfo tooTall = inspect(jpegWithSof(0xc0, 100, 241));
  CHECK(!jpegFitsDisplay(tooTall, 320, 240));

  RUN_DONE();
}

#include "jpegcheck.h"

static bool readU16(JpegReadByte readByte, void* context, int& value) {
  const int high = readByte(context);
  const int low = readByte(context);
  if (high < 0 || low < 0) return false;
  value = (high << 8) | low;
  return true;
}

static bool isStandaloneMarker(int marker) {
  return marker == 0x01 || marker == 0xd8 ||
    (marker >= 0xd0 && marker <= 0xd7);
}

static bool isStartOfFrame(int marker) {
  switch (marker) {
    case 0xc0: case 0xc1: case 0xc2: case 0xc3:
    case 0xc5: case 0xc6: case 0xc7:
    case 0xc9: case 0xca: case 0xcb:
    case 0xcd: case 0xce: case 0xcf:
      return true;
    default:
      return false;
  }
}

JpegInfo jpegInspect(JpegReadByte readByte, void* context) {
  if (readByte == nullptr || readByte(context) != 0xff ||
      readByte(context) != 0xd8)
    return {};

  while (true) {
    int prefix;
    do {
      prefix = readByte(context);
      if (prefix < 0) return {};
    } while (prefix != 0xff);

    int marker;
    do {
      marker = readByte(context);
      if (marker < 0) return {};
    } while (marker == 0xff);
    if (marker == 0x00) continue;
    if (isStandaloneMarker(marker)) continue;
    if (marker == 0xd9 || marker == 0xda) return {};

    int segmentLength;
    if (!readU16(readByte, context, segmentLength) || segmentLength < 2)
      return {};
    int payloadBytes = segmentLength - 2;

    if (isStartOfFrame(marker)) {
      if (payloadBytes < 6 || readByte(context) < 0) return {};
      int height;
      int width;
      if (!readU16(readByte, context, height) ||
          !readU16(readByte, context, width) ||
          width <= 0 || height <= 0)
        return {};
      JpegEncoding encoding = JpegEncoding::Unsupported;
      if (marker == 0xc0) encoding = JpegEncoding::Baseline;
      else if (marker == 0xc2) encoding = JpegEncoding::Progressive;
      return {encoding, width, height};
    }

    while (payloadBytes-- > 0) {
      if (readByte(context) < 0) return {};
    }
  }
}

bool jpegFitsDisplay(const JpegInfo& info, int maxWidth, int maxHeight) {
  return info.encoding == JpegEncoding::Baseline &&
    info.width > 0 && info.height > 0 &&
    info.width <= maxWidth && info.height <= maxHeight;
}

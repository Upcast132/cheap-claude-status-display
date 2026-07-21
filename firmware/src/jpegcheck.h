#pragma once

enum class JpegEncoding {
  Baseline,
  Progressive,
  Unsupported,
  Invalid,
};

struct JpegInfo {
  JpegEncoding encoding = JpegEncoding::Invalid;
  int width = 0;
  int height = 0;
};

using JpegReadByte = int (*)(void* context);

JpegInfo jpegInspect(JpegReadByte readByte, void* context);
bool jpegFitsDisplay(const JpegInfo& info, int maxWidth, int maxHeight);

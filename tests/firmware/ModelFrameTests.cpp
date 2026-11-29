#include "../../firmware/SmartMatrix/ModelFrame.h"

using model_api::ParseFrame;
using model_api::ParseProviderUrl;
using model_api::ProviderUrl;
using model_api::FrameError;

namespace {

constexpr bool Addresses() {
  ProviderUrl url{};
  return ParseProviderUrl("http://192.168.1.10:11434/v1/", url) &&
      !url.tls && url.port == 11434 && url.host == "192.168.1.10" && url.path == "/v1" &&
      ParseProviderUrl("https://api.openai.com/v1", url) &&
      url.tls && url.port == 443 && url.host == "api.openai.com" && url.path == "/v1" &&
      ParseProviderUrl("HTTPS://provider.test:8443", url) &&
      url.tls && url.port == 8443 && url.path.empty() &&
      ParseProviderUrl("http://localhost", url) && !url.tls && url.port == 80 &&
      !ParseProviderUrl("ftp://provider.test", url) &&
      !ParseProviderUrl("https://key@provider.test/v1", url) &&
      !ParseProviderUrl("https://provider.test/v1?api_key=test", url) &&
      !ParseProviderUrl("https://provider.test/v1#fragment", url) &&
      !ParseProviderUrl("https://provider.test:0/v1", url) &&
      !ParseProviderUrl("https://provider.test:65536/v1", url) &&
      !ParseProviderUrl("https://provider.test\r\n/v1", url);
}

#define BLACK "\"................\","
#define FULL_ROWS "\"\\u0053WGOB...........\"," \
    BLACK BLACK BLACK BLACK BLACK BLACK BLACK BLACK BLACK BLACK BLACK BLACK BLACK BLACK \
    "\"...............N\""

constexpr bool DetectsFrame() {
  matrix::Rgb frame[matrix::PixelCount]{};
  return ParseFrame(" \n{\"rows\":[" FULL_ROWS "]}\t", frame) == FrameError::None &&
      frame[0].r == 255 && frame[0].g == 204 && frame[0].b == 153 &&
      frame[1].r == 255 && frame[1].g == 255 && frame[1].b == 255 &&
      frame[3].r == 255 && frame[3].g == 128 && frame[3].b == 0 &&
      frame[4].r == 0 && frame[4].g == 0 && frame[4].b == 255 &&
      frame[16].r == 0 && frame[16].g == 0 && frame[16].b == 0 &&
      frame[255].r == 160 && frame[255].g == 82 && frame[255].b == 45;
}

constexpr bool PadsFrame() {
  matrix::Rgb frame[matrix::PixelCount]{};
  for (auto& pixel : frame) {
    pixel = {255, 255, 255};
  }
  if (ParseFrame(R"({"rows":["R","",".B"]})", frame) != FrameError::None) {
    return false;
  }
  for (unsigned i = 0; i < matrix::PixelCount; ++i) {
    if (frame[i].r != (i == 0 ? 255 : 0) || frame[i].g != 0 ||
        frame[i].b != (i == 33 ? 255 : 0)) {
      return false;
    }
  }
  return true;
}

constexpr bool CropsFrame() {
  matrix::Rgb frame[matrix::PixelCount]{};
  return ParseFrame("{\"rows\":[\"R..............GW\"," FULL_ROWS "]}", frame) == FrameError::None &&
      frame[0].r == 255 && frame[0].g == 0 && frame[0].b == 0 &&
      frame[15].r == 0 && frame[15].g == 255 && frame[15].b == 0 &&
      frame[16].r == 255 && frame[16].g == 204 && frame[16].b == 153 &&
      frame[255].r == 0 && frame[255].g == 0 && frame[255].b == 0;
}

constexpr FrameError FrameErrorFor(std::string_view json) {
  matrix::Rgb frame[matrix::PixelCount]{};
  return ParseFrame(json, frame);
}

static_assert(Addresses());
static_assert(DetectsFrame());
static_assert(PadsFrame());
static_assert(CropsFrame());
static_assert(FrameErrorFor("{\"rows\":[" FULL_ROWS "],\"rows\":[]}") == FrameError::JsonShape);
static_assert(FrameErrorFor("{\"rows\":[" FULL_ROWS "],\"extra\":1}") == FrameError::JsonShape);
static_assert(FrameErrorFor("{\"rows\":[" FULL_ROWS ",]}") == FrameError::JsonShape);
static_assert(FrameErrorFor("{\"rows\":[" FULL_ROWS "]} trailing") == FrameError::JsonShape);
static_assert(FrameErrorFor("```json\n{\"rows\":[" FULL_ROWS "]}\n```") == FrameError::JsonShape);
static_assert(FrameErrorFor("{\"rows\":[\"...............") == FrameError::JsonShape);
static_assert(FrameErrorFor("{\"rows\":[]}") == FrameError::EmptyRows);
static_assert(FrameErrorFor("{\"rows\":[" FULL_ROWS ",null]}") == FrameError::JsonShape);
static_assert(FrameErrorFor("{\"rows\":[\"?...............\"," FULL_ROWS "]}") == FrameError::PaletteSymbol);
static_assert(FrameErrorFor(R"({"rows":["................?"]})") == FrameError::PaletteSymbol);
static_assert(FrameErrorFor("{\"rows\":[" FULL_ROWS ",\"?\"]}") == FrameError::PaletteSymbol);

#undef FULL_ROWS
#undef BLACK

}  // namespace

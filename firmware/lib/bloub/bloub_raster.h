#ifndef BLOUB_RASTER_H
#define BLOUB_RASTER_H

#include <stddef.h>
#include <stdint.h>

#include "bloub_types.h"

namespace bloub {

// Portable monochrome rasteriser for a BotFrame.
//
// Reproduces BloubBot.vue's SVG layer order in grayscale coverage:
//   black background
//   -> back halves of arcs
//   -> dots when frame.dotsBehind (burst particles)
//   -> body group: opaque paper (black) backing over the silhouette, then ink
//      (white) masked by the silhouette minus eyes and notification notch
//      (group opacity = frame.bodyAlpha)
//   -> remaining dots (front)
//   -> notification pastille (Bloub blue, white in monochrome)
//   -> front halves of arcs
// The accumulated coverage in [0, 1] is finally converted to pure black and
// white with an ordered 8x8 Bayer dither, so partial alpha (arc fades,
// particles, eye depth/alpha and edge anti-aliasing) becomes deterministic
// stippling.
//
// All frame coordinates are relative to the ball centre in pixels (engine
// scale, 70 for the 320x172 companion face). The tear-shaped dot path is
// stored in units of ball radius and scaled by the same `scale` value, like
// BloubBot.vue's `scale(R)` on shaped dots.
//
// The rasteriser owns no heap memory: the caller supplies two width*height
// byte buffers (coverage accumulator and scratch mask). All work arrays are
// fixed-size members sized for the 320x172 target.
class Rasterizer {
public:
    static constexpr int kMaxWidth = 320;
    static constexpr int kMaxHeight = 172;
    static constexpr int kBodySubdivisions = 8;
    static constexpr int kMaxPolygonVertices = kProfileSamples * kBodySubdivisions;
    static constexpr int kSubScanlines = 32;
    static constexpr int kEyeSemicircleSteps = 24;
    static constexpr int kMaxEyePoints = 2 * (kEyeSemicircleSteps + 1);
    static constexpr int kCircleSamplesPerAxis = 16;
    // Maximum sub-samples per pixel axis for arc stroke union (used for buffer
    // sizing). The actual per-axis count is set at runtime via
    // setArcSamplesPerAxis(); simple states with few or no arcs use 2x2 (4
    // samples/pixel), complex states like orbit use 4x4 (16 samples/pixel).
    static constexpr int kMaxArcSamplesPerAxis = 8;
    static constexpr int kMaxArcSampleCount = kMaxArcSamplesPerAxis * kMaxArcSamplesPerAxis;

    // accum, scratch: width*height bytes each. subMask: width*height*
    // kMaxArcSampleCount bytes (allocated at max; runtime usage may be less).
    Rasterizer(uint8_t* accum, uint8_t* scratch, uint8_t* subMask,
               int width = kMaxWidth, int height = kMaxHeight);

    static size_t bufferBytes(int width = kMaxWidth, int height = kMaxHeight) {
        return static_cast<size_t>(width) * static_cast<size_t>(height);
    }
    static size_t subMaskBytes(int width = kMaxWidth, int height = kMaxHeight) {
        return static_cast<size_t>(width) * static_cast<size_t>(height) *
               static_cast<size_t>(kMaxArcSampleCount);
    }

    int width() const { return m_width; }
    int height() const { return m_height; }

    // Runtime arc sub-sample control. Call before render() to trade quality
    // for speed: 2x2 (4 samples/pixel) for simple states, 4x4 (16 samples/
    // pixel) for complex arc states like orbit.
    void setArcSamplesPerAxis(int n);
    int arcSamplesPerAxis() const { return m_arcSamplesPerAxis; }

    // Renders one frame onto a black canvas.
    void render(const BotFrame& frame, double scale);

    // Continuous monochrome coverage after the last render (0 black, 255 white).
    uint8_t coverageAt(int x, int y) const {
        if (x < 0 || x >= m_width || y < 0 || y >= m_height) return 0;
        return m_accum[y * m_width + x];
    }

    // Final ordered-dithered 1-bit value (true = white).
    bool pixelWhite(int x, int y) const;

    // Writes the dithered frame to an RGB565 buffer using the two caller colors.
    void writeRgb565(uint16_t* dst, int dstStride,
                     uint16_t white, uint16_t black) const;

private:
    struct ScreenPoint {
        float x;
        float y;
    };

    struct Edge {
        float yMin;
        float yMax;
        float x0;
        float dxdy;
    };

    struct BBox {
        int x0;
        int y0;
        int x1;  // inclusive
        int y1;  // inclusive
        bool empty;
    };

    // Polygon fill modes for rasterizePolygon().
    enum class PolygonMode {
        ReplaceScratch,   // scratch = polygon coverage
        MultiplyScratch,  // scratch *= (1 - polygon coverage * alpha)
    };

    // Primitives
    void clearAccum();
    void drawArcLayer(const BotFrame& frame, bool back);
    void drawDot(const DotRender& dot);
    void drawNotification(const BotFrame& frame);
    void drawBody(const BotFrame& frame);
    int buildEyePolygon(const RenderedEye& eye);

    int buildBodyPolygon(const BotFrame& frame);
    bool rasterizePolygon(const ScreenPoint* pts, int count, BBox& bbox,
                          PolygonMode mode, float alpha);
    bool fillPolygonCoverage(const ScreenPoint* pts, int count, BBox& bbox);
    void multiplyScratch(const ScreenPoint* pts, int count, float alpha);
    void compositePolygonWhite(const ScreenPoint* pts, int count, float alpha);
    void compositeCircleWhite(float cx, float cy, float r, float alpha);
    bool rasterizeArcMask(const ArcSpec& spec, bool back, bool clearMask, BBox& clip);
    void rasterizeArcSegmentMask(float ax, float ay, float bx, float by,
                                 float halfWidth, const BBox& clip);
    void compositeArcMask(const BBox& bbox, float opacity);
    void clearSubMask(const BBox& bbox);

    // Low-level helpers
    static float sqrtf_(float v) { return __builtin_sqrtf(v); }
    static float fabsf_(float v) { return __builtin_fabsf(v); }
    static float floorf_(float v) { return __builtin_floorf(v); }
    static float ceilf_(float v) { return __builtin_ceilf(v); }
    static float clampf_(float v, float lo, float hi) {
        return v < lo ? lo : (v > hi ? hi : v);
    }
    static float circleCoverage(float cx, float cy, float r, float px, float py);
    static float clamp01(float v) { return clampf_(v, 0.0f, 1.0f); }
    void whiteOver(int index, float alpha);
    void clearScratch(const BBox& bbox);

    int m_width;
    int m_height;
    uint8_t* m_accum;
    uint8_t* m_scratch;
    uint8_t* m_subMask;
    float m_cx;
    float m_cy;
    double m_scale;
    int m_arcSamplesPerAxis;  // runtime sub-samples per axis (2 or 4)

    // Fixed work storage (sized for kMaxWidth x kMaxHeight).
    Edge m_edges[kMaxPolygonVertices];
    int16_t m_active[kMaxPolygonVertices];
    float m_xs[kMaxPolygonVertices];
    float m_rowCover[kMaxWidth];
    ScreenPoint m_poly[kMaxPolygonVertices];
    ArcRender m_arcRender;
};

}  // namespace bloub

#endif  // BLOUB_RASTER_H

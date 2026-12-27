#include "bloub_raster.h"

#include "bloub_data.h"
#include "bloub_math.h"

namespace bloub {

namespace {

// Standard 8x8 Bayer ordered-dither threshold matrix (values 0..63).
constexpr uint8_t kBayer8[8][8] = {
    {0, 32, 8, 40, 2, 34, 10, 42},
    {48, 16, 56, 24, 50, 18, 58, 26},
    {12, 44, 4, 36, 14, 46, 6, 38},
    {60, 28, 52, 20, 62, 30, 54, 22},
    {3, 35, 11, 43, 1, 33, 9, 41},
    {51, 19, 59, 27, 49, 17, 57, 25},
    {15, 47, 7, 39, 13, 45, 5, 37},
    {63, 31, 55, 23, 61, 29, 53, 21},
};

}  // namespace

Rasterizer::Rasterizer(uint8_t* accum, uint8_t* scratch, uint8_t* subMask,
                       int width, int height)
    : m_width(width)
    , m_height(height)
    , m_accum(accum)
    , m_scratch(scratch)
    , m_subMask(subMask)
    , m_cx(0.0f)
    , m_cy(0.0f)
    , m_scale(70.0)
    , m_arcSamplesPerAxis(2)
{
    if (m_width > kMaxWidth) m_width = kMaxWidth;
    if (m_height > kMaxHeight) m_height = kMaxHeight;
    if (m_width < 1) m_width = 1;
    if (m_height < 1) m_height = 1;
    m_cx = static_cast<float>(m_width) * 0.5f;
    m_cy = static_cast<float>(m_height) * 0.5f;
}

void Rasterizer::clearAccum() {
    const int total = m_width * m_height;
    for (int i = 0; i < total; ++i) {
        m_accum[i] = 0;
    }
}

void Rasterizer::clearScratch(const BBox& bbox) {
    if (bbox.empty) return;
    for (int y = bbox.y0; y <= bbox.y1; ++y) {
        uint8_t* row = m_scratch + static_cast<size_t>(y) * static_cast<size_t>(m_width);
        for (int x = bbox.x0; x <= bbox.x1; ++x) {
            row[x] = 0;
        }
    }
}

float Rasterizer::circleCoverage(float cx, float cy, float r, float px, float py) {
    if (r <= 0.0f) return 0.0f;
    // Pixel (px, py) is the centre of the unit pixel square. Sample a regular
    // NxN grid inside that square and count samples inside the circle.
    const float pixelX = px - 0.5f;
    const float pixelY = py - 0.5f;
    const float dxMin = pixelX - cx;
    const float dxMax = dxMin + 1.0f;
    const float dyMin = pixelY - cy;
    const float dyMax = dyMin + 1.0f;
    const float r2 = r * r;
    // Quick accept/reject using the four pixel corners / nearest point.
    if (dxMin * dxMin + dyMin * dyMin > r2 && dxMax * dxMax + dyMin * dyMin > r2 &&
        dxMin * dxMin + dyMax * dyMax > r2 && dxMax * dxMax + dyMax * dyMax > r2) {
        // Circle could still poke into the pixel through an edge midpoint.
        const float nx = clampf_(cx, pixelX, pixelX + 1.0f) - cx;
        const float ny = clampf_(cy, pixelY, pixelY + 1.0f) - cy;
        if (nx * nx + ny * ny >= r2) return 0.0f;
    }
    if (clampf_(cx, pixelX, pixelX + 1.0f) == cx &&
        clampf_(cy, pixelY, pixelY + 1.0f) == cy) {
        // Circle centre inside the pixel; check far corner distance.
        float far = 0.0f;
        const float fx = cx < pixelX + 0.5f ? dxMax : dxMin;
        const float fy = cy < pixelY + 0.5f ? dyMax : dyMin;
        far = sqrtf_(fx * fx + fy * fy);
        if (far <= r) return 1.0f;
    }
    constexpr int N = kCircleSamplesPerAxis;
    constexpr float invN = 1.0f / static_cast<float>(N);
    int hits = 0;
    for (int sy = 0; sy < N; ++sy) {
        const float dy = pixelY + (static_cast<float>(sy) + 0.5f) * invN - cy;
        const float dy2 = dy * dy;
        for (int sx = 0; sx < N; ++sx) {
            const float dx = pixelX + (static_cast<float>(sx) + 0.5f) * invN - cx;
            if (dx * dx + dy2 <= r2) ++hits;
        }
    }
    return static_cast<float>(hits) * (invN * invN);
}

void Rasterizer::whiteOver(int index, float alpha) {
    if (alpha <= 0.0f) return;
    if (alpha > 1.0f) alpha = 1.0f;
    const float v = static_cast<float>(m_accum[index]) +
                    (255.0f - static_cast<float>(m_accum[index])) * alpha;
    int iv = static_cast<int>(v + 0.5f);
    if (iv < 0) iv = 0;
    if (iv > 255) iv = 255;
    m_accum[index] = static_cast<uint8_t>(iv);
}

// ---------------------------------------------------------------- polygons

bool Rasterizer::rasterizePolygon(const ScreenPoint* pts, int count, BBox& bbox,
                                  PolygonMode mode, float alpha) {
    bbox.empty = true;
    if (!pts || count < 3) return false;
    if (mode == PolygonMode::MultiplyScratch && alpha <= 0.0f) return false;
    if (alpha > 1.0f) alpha = 1.0f;

    float minx = pts[0].x;
    float maxx = pts[0].x;
    float miny = pts[0].y;
    float maxy = pts[0].y;
    for (int i = 1; i < count; ++i) {
        if (pts[i].x < minx) minx = pts[i].x;
        if (pts[i].x > maxx) maxx = pts[i].x;
        if (pts[i].y < miny) miny = pts[i].y;
        if (pts[i].y > maxy) maxy = pts[i].y;
    }

    int x0 = static_cast<int>(floorf_(minx));
    int x1 = static_cast<int>(ceilf_(maxx)) - 1;
    int y0 = static_cast<int>(floorf_(miny));
    int y1 = static_cast<int>(ceilf_(maxy)) - 1;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= m_width) x1 = m_width - 1;
    if (y1 >= m_height) y1 = m_height - 1;
    if (x0 > x1 || y0 > y1) return false;

    bbox.x0 = x0;
    bbox.y0 = y0;
    bbox.x1 = x1;
    bbox.y1 = y1;
    bbox.empty = false;
    if (mode == PolygonMode::ReplaceScratch) {
        clearScratch(bbox);
    }

    int edgeCount = 0;
    for (int i = 0; i < count; ++i) {
        const ScreenPoint& a = pts[i];
        const ScreenPoint& b = pts[(i + 1) % count];
        if (a.y == b.y) continue;
        float ax = a.x;
        float ay = a.y;
        float bx = b.x;
        float by = b.y;
        if (ay > by) {
            const float tx = ax;
            ax = bx;
            bx = tx;
            const float ty = ay;
            ay = by;
            by = ty;
        }
        Edge& e = m_edges[edgeCount++];
        e.yMin = ay;
        e.yMax = by;
        e.x0 = ax;
        e.dxdy = (bx - ax) / (by - ay);
    }
    if (edgeCount < 2) return false;

    // Insertion sort edges by yMin.
    for (int i = 1; i < edgeCount; ++i) {
        const Edge key = m_edges[i];
        int j = i - 1;
        while (j >= 0 && m_edges[j].yMin > key.yMin) {
            m_edges[j + 1] = m_edges[j];
            --j;
        }
        m_edges[j + 1] = key;
    }

    int activeCount = 0;
    int nextEdge = 0;
    constexpr float invS = 1.0f / static_cast<float>(kSubScanlines);
    const float clipRight = static_cast<float>(x1 + 1);

    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            m_rowCover[x] = 0.0f;
        }

        for (int s = 0; s < kSubScanlines; ++s) {
            const float ys = static_cast<float>(y) + (static_cast<float>(s) + 0.5f) * invS;

            while (nextEdge < edgeCount && m_edges[nextEdge].yMin <= ys) {
                m_active[activeCount++] = static_cast<int16_t>(nextEdge);
                ++nextEdge;
            }

            int crossCount = 0;
            int writeActive = 0;
            for (int k = 0; k < activeCount; ++k) {
                const int ei = m_active[k];
                const Edge& e = m_edges[ei];
                if (ys >= e.yMax) continue;
                m_active[writeActive++] = m_active[k];
                m_xs[crossCount++] = e.x0 + (ys - e.yMin) * e.dxdy;
            }
            activeCount = writeActive;

            // Insertion sort the intersections of this sub-scanline.
            for (int i = 1; i < crossCount; ++i) {
                const float key = m_xs[i];
                int j = i - 1;
                while (j >= 0 && m_xs[j] > key) {
                    m_xs[j + 1] = m_xs[j];
                    --j;
                }
                m_xs[j + 1] = key;
            }

            for (int k = 0; k + 1 < crossCount; k += 2) {
                float xa = m_xs[k];
                float xb = m_xs[k + 1];
                if (xb <= static_cast<float>(x0) || xa >= clipRight) continue;
                if (xa < static_cast<float>(x0)) xa = static_cast<float>(x0);
                if (xb > clipRight) xb = clipRight;
                if (xb <= xa) continue;

                int ix0 = static_cast<int>(floorf_(xa));
                int ix1 = static_cast<int>(ceilf_(xb)) - 1;
                if (ix0 < x0) ix0 = x0;
                if (ix1 > x1) ix1 = x1;
                for (int ix = ix0; ix <= ix1; ++ix) {
                    float l = xa > static_cast<float>(ix) ? xa : static_cast<float>(ix);
                    float r = xb < static_cast<float>(ix + 1) ? xb : static_cast<float>(ix + 1);
                    if (r > l) m_rowCover[ix] += (r - l) * invS;
                }
            }
        }

        uint8_t* row = m_scratch + static_cast<size_t>(y) * static_cast<size_t>(m_width);
        if (mode == PolygonMode::ReplaceScratch) {
            for (int x = x0; x <= x1; ++x) {
                float cov = m_rowCover[x];
                if (cov <= 0.0f) continue;
                if (cov > 1.0f) cov = 1.0f;
                int v = static_cast<int>(cov * 255.0f + 0.5f);
                if (v > 255) v = 255;
                row[x] = static_cast<uint8_t>(v);
            }
        } else {
            for (int x = x0; x <= x1; ++x) {
                float cov = m_rowCover[x];
                if (cov <= 0.0f) continue;
                if (cov > 1.0f) cov = 1.0f;
                const float factor = 1.0f - cov * alpha;
                const float v = static_cast<float>(row[x]) * (factor > 0.0f ? factor : 0.0f);
                int iv = static_cast<int>(v + 0.5f);
                if (iv < 0) iv = 0;
                if (iv > 255) iv = 255;
                row[x] = static_cast<uint8_t>(iv);
            }
        }
    }
    return true;
}

bool Rasterizer::fillPolygonCoverage(const ScreenPoint* pts, int count, BBox& bbox) {
    return rasterizePolygon(pts, count, bbox, PolygonMode::ReplaceScratch, 1.0f);
}

void Rasterizer::multiplyScratch(const ScreenPoint* pts, int count, float alpha) {
    BBox bbox;
    rasterizePolygon(pts, count, bbox, PolygonMode::MultiplyScratch, alpha);
}

void Rasterizer::compositePolygonWhite(const ScreenPoint* pts, int count, float alpha) {
    if (alpha <= 0.0f) return;
    if (alpha > 1.0f) alpha = 1.0f;
    BBox bbox;
    if (!fillPolygonCoverage(pts, count, bbox)) return;
    for (int y = bbox.y0; y <= bbox.y1; ++y) {
        const size_t rowOffset = static_cast<size_t>(y) * static_cast<size_t>(m_width);
        for (int x = bbox.x0; x <= bbox.x1; ++x) {
            const uint8_t cov = m_scratch[rowOffset + static_cast<size_t>(x)];
            if (cov == 0) continue;
            whiteOver(static_cast<int>(rowOffset) + x,
                      alpha * (static_cast<float>(cov) / 255.0f));
        }
    }
}

void Rasterizer::compositeCircleWhite(float cx, float cy, float r, float alpha) {
    if (r <= 0.0f || alpha <= 0.0f) return;
    if (alpha > 1.0f) alpha = 1.0f;
    int x0 = static_cast<int>(floorf_(cx - r - 1.0f));
    int x1 = static_cast<int>(ceilf_(cx + r + 1.0f)) - 1;
    int y0 = static_cast<int>(floorf_(cy - r - 1.0f));
    int y1 = static_cast<int>(ceilf_(cy + r + 1.0f)) - 1;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= m_width) x1 = m_width - 1;
    if (y1 >= m_height) y1 = m_height - 1;
    if (x0 > x1 || y0 > y1) return;

    for (int y = y0; y <= y1; ++y) {
        const float py = static_cast<float>(y) + 0.5f;
        const size_t rowOffset = static_cast<size_t>(y) * static_cast<size_t>(m_width);
        for (int x = x0; x <= x1; ++x) {
            const float px = static_cast<float>(x) + 0.5f;
            const float cov = circleCoverage(cx, cy, r, px, py);
            if (cov <= 0.0f) continue;
            whiteOver(static_cast<int>(rowOffset) + x, alpha * cov);
        }
    }
}

// -------------------------------------------------------------------- eyes

// Bloub draws each eye as capsulePath(cfg.w * R, cfg.h * R) transformed by
// the SVG matrix (which carries gaze projection, tilt and the blink's screen
// vertical squash). Build the transformed stadium as a screen-space polygon
// and rasterise it with the same area-coverage scanliner as the body. A
// centre-distance SDF approximation breaks down during blinks, where the
// vertical matrix scale drops near zero and the capsule becomes a sub-pixel
// sliver.
int Rasterizer::buildEyePolygon(const RenderedEye& eye) {
    const float hw = static_cast<float>(eye.w) * 0.5f;
    const float hh = static_cast<float>(eye.h) * 0.5f;
    if (hw <= 1e-4f || hh <= 1e-4f) return 0;

    const float a = static_cast<float>(eye.a);
    const float b = static_cast<float>(eye.b);
    const float c = static_cast<float>(eye.c);
    const float d = static_cast<float>(eye.d);
    const float tx = m_cx + static_cast<float>(eye.e);
    const float ty = m_cy + static_cast<float>(eye.f);

    constexpr int steps = kEyeSemicircleSteps;
    const double pi = kPi;
    int n = 0;
    auto emit = [&](double u, double v) {
        const float uf = static_cast<float>(u);
        const float vf = static_cast<float>(v);
        m_poly[n].x = tx + a * uf + c * vf;
        m_poly[n].y = ty + b * uf + d * vf;
        ++n;
    };

    if (hh >= hw) {
        // Vertical stadium (or circle): caps centred at (0, +-core).
        const double r = hw;
        const double core = hh - hw;
        for (int i = 0; i <= steps; ++i) {
            const double theta = pi * static_cast<double>(i) / static_cast<double>(steps);
            emit(r * bcos(theta), core + r * bsin(theta));
        }
        for (int i = 0; i <= steps; ++i) {
            const double theta = pi + pi * static_cast<double>(i) / static_cast<double>(steps);
            emit(r * bcos(theta), -core + r * bsin(theta));
        }
    } else {
        // Horizontal stadium: caps centred at (+-core, 0).
        const double r = hh;
        const double core = hw - hh;
        for (int i = 0; i <= steps; ++i) {
            const double theta = -0.5 * pi + pi * static_cast<double>(i) / static_cast<double>(steps);
            emit(core + r * bcos(theta), r * bsin(theta));
        }
        for (int i = 0; i <= steps; ++i) {
            const double theta = 0.5 * pi + pi * static_cast<double>(i) / static_cast<double>(steps);
            emit(-core + r * bcos(theta), r * bsin(theta));
        }
    }
    return n;
}

// -------------------------------------------------------------------- body

int Rasterizer::buildBodyPolygon(const BotFrame& frame) {
    int n = 0;
    m_poly[n].x = m_cx + static_cast<float>(frame.bodyP[0].x);
    m_poly[n].y = m_cy + static_cast<float>(frame.bodyP[0].y);
    ++n;
    constexpr float invSub = 1.0f / static_cast<float>(kBodySubdivisions);
    for (int i = 0; i < kProfileSamples; ++i) {
        const int j = (i + 1) % kProfileSamples;
        const float x0 = m_cx + static_cast<float>(frame.bodyP[i].x);
        const float y0 = m_cy + static_cast<float>(frame.bodyP[i].y);
        const float x1 = m_cx + static_cast<float>(frame.bodyC1[i].x);
        const float y1 = m_cy + static_cast<float>(frame.bodyC1[i].y);
        const float x2 = m_cx + static_cast<float>(frame.bodyC2[i].x);
        const float y2 = m_cy + static_cast<float>(frame.bodyC2[i].y);
        const float x3 = m_cx + static_cast<float>(frame.bodyP[j].x);
        const float y3 = m_cy + static_cast<float>(frame.bodyP[j].y);
        for (int s = 1; s <= kBodySubdivisions; ++s) {
            if (i == kProfileSamples - 1 && s == kBodySubdivisions) break;
            const float t = static_cast<float>(s) * invSub;
            const float u = 1.0f - t;
            const float b0 = u * u * u;
            const float b1 = 3.0f * u * u * t;
            const float b2 = 3.0f * u * t * t;
            const float b3 = t * t * t;
            m_poly[n].x = b0 * x0 + b1 * x1 + b2 * x2 + b3 * x3;
            m_poly[n].y = b0 * y0 + b1 * y1 + b2 * y2 + b3 * y3;
            ++n;
        }
    }
    return n;
}

void Rasterizer::drawBody(const BotFrame& frame) {
    const float groupAlpha = clamp01(static_cast<float>(frame.bodyAlpha));
    if (groupAlpha <= 0.0f) return;
    const int count = buildBodyPolygon(frame);
    BBox bbox;
    if (!fillPolygonCoverage(m_poly, count, bbox)) return;

    // BloubBot.vue's body group contains an opaque paper (black) backing over
    // the silhouette B, then the masked ink (white) layer M <= B, so the
    // offscreen group has premultiplied white M and alpha B. With group
    // opacity g, over backdrop `acc`:
    //   out = acc * (1 - B*g) + M*g
    // Apply the black backing first, carve the masks out of scratch (B -> M),
    // then add the ink. Splitting the two terms keeps everything exact even
    // for g != 1 and lets scratch be reused for the mask.
    for (int y = bbox.y0; y <= bbox.y1; ++y) {
        const size_t rowOffset = static_cast<size_t>(y) * static_cast<size_t>(m_width);
        for (int x = bbox.x0; x <= bbox.x1; ++x) {
            const uint8_t bodyQ = m_scratch[rowOffset + static_cast<size_t>(x)];
            if (bodyQ == 0) continue;
            const float Bv = static_cast<float>(bodyQ) / 255.0f;
            const int idx = static_cast<int>(rowOffset) + x;
            const float acc = static_cast<float>(m_accum[idx]) / 255.0f;
            const float out = acc * (1.0f - Bv * groupAlpha);
            int iv = static_cast<int>(out * 255.0f + 0.5f);
            if (iv < 0) iv = 0;
            if (iv > 255) iv = 255;
            m_accum[idx] = static_cast<uint8_t>(iv);
        }
    }

    // Eyes carve coverage * alpha out of the white ink mask.
    for (int i = 0; i < frame.eyeCount && i < 2; ++i) {
        const RenderedEye& e = frame.eyes[i];
        const float alpha = clamp01(static_cast<float>(e.alpha));
        if (alpha <= 0.0f) continue;
        const int n = buildEyePolygon(e);
        if (n >= 3) multiplyScratch(m_poly, n, alpha);
    }

    // Notification notch is a black circle in the mask.
    if (frame.hasNotch && frame.notchR > 0.0) {
        const float ncx = m_cx + static_cast<float>(frame.notchX);
        const float ncy = m_cy + static_cast<float>(frame.notchY);
        const float nr = static_cast<float>(frame.notchR);
        int x0 = static_cast<int>(floorf_(ncx - nr)) - 1;
        int x1 = static_cast<int>(ceilf_(ncx + nr)) + 1;
        int y0 = static_cast<int>(floorf_(ncy - nr)) - 1;
        int y1 = static_cast<int>(ceilf_(ncy + nr)) + 1;
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 >= m_width) x1 = m_width - 1;
        if (y1 >= m_height) y1 = m_height - 1;
        for (int y = y0; y <= y1; ++y) {
            const float py = static_cast<float>(y) + 0.5f;
            const size_t rowOffset = static_cast<size_t>(y) * static_cast<size_t>(m_width);
            for (int x = x0; x <= x1; ++x) {
                if (x < bbox.x0 || x > bbox.x1 || y < bbox.y0 || y > bbox.y1) continue;
                uint8_t& cell = m_scratch[rowOffset + static_cast<size_t>(x)];
                if (cell == 0) continue;
                const float px = static_cast<float>(x) + 0.5f;
                const float cov = circleCoverage(ncx, ncy, nr, px, py);
                if (cov <= 0.0f) continue;
                const float v = static_cast<float>(cell) * (1.0f - cov);
                int iv = static_cast<int>(v + 0.5f);
                if (iv < 0) iv = 0;
                if (iv > 255) iv = 255;
                cell = static_cast<uint8_t>(iv);
            }
        }
    }

    // Add the masked white ink.
    for (int y = bbox.y0; y <= bbox.y1; ++y) {
        const size_t rowOffset = static_cast<size_t>(y) * static_cast<size_t>(m_width);
        for (int x = bbox.x0; x <= bbox.x1; ++x) {
            const uint8_t inkQ = m_scratch[rowOffset + static_cast<size_t>(x)];
            if (inkQ == 0) continue;
            const int idx = static_cast<int>(rowOffset) + x;
            const float v = static_cast<float>(m_accum[idx]) +
                            static_cast<float>(inkQ) * groupAlpha;
            int iv = static_cast<int>(v + 0.5f);
            if (iv < 0) iv = 0;
            if (iv > 255) iv = 255;
            m_accum[idx] = static_cast<uint8_t>(iv);
        }
    }
}

// -------------------------------------------------------------------- dots

void Rasterizer::drawDot(const DotRender& dot) {
    if (dot.opacity <= 0.0) return;
    if (dot.shape == DotShape::Tear) {
        const Point* tear = tearPolygon();
        const int count = tearPolygonCount();
        if (count < 3 || count > kMaxPolygonVertices) return;
        const double phi = dot.rot * kPi / 180.0;
        const float c = static_cast<float>(bcos(phi));
        const float s = static_cast<float>(bsin(phi));
        const float R = static_cast<float>(m_scale);
        const float ox = m_cx + static_cast<float>(dot.x);
        const float oy = m_cy + static_cast<float>(dot.y);
        for (int i = 0; i < count; ++i) {
            const float lx = static_cast<float>(tear[i].x) * R;
            const float ly = static_cast<float>(tear[i].y) * R;
            m_poly[i].x = ox + lx * c - ly * s;
            m_poly[i].y = oy + lx * s + ly * c;
        }
        compositePolygonWhite(m_poly, count, clamp01(static_cast<float>(dot.opacity)));
        return;
    }

    // Bloub's dotAttrs mixes paper (#000) and ink (#fff) into an 8-bit hex
    // gray (round(255 * depth)), then applies fill-opacity = dot.opacity.
    float depth = 1.0f;
    if (dot.hasDepth) {
        const double d = clamp(dot.depth, 0.0, 1.0);
        depth = static_cast<float>(bfloor(d * 255.0 + 0.5) / 255.0);
    }
    const float alpha = clamp01(static_cast<float>(dot.opacity)) * depth;
    if (alpha <= 0.0f) return;
    compositeCircleWhite(m_cx + static_cast<float>(dot.x),
                         m_cy + static_cast<float>(dot.y),
                         static_cast<float>(dot.r), alpha);
}

void Rasterizer::drawNotification(const BotFrame& frame) {
    if (!frame.hasNotif || frame.notifR <= 0.0) return;
    compositeCircleWhite(m_cx + static_cast<float>(frame.notifX),
                         m_cy + static_cast<float>(frame.notifY),
                         static_cast<float>(frame.notifR), 1.0f);
}

// -------------------------------------------------------------------- arcs

void Rasterizer::clearSubMask(const BBox& bbox) {
    if (bbox.empty) return;
    const int kCount = m_arcSamplesPerAxis * m_arcSamplesPerAxis;
    for (int y = bbox.y0; y <= bbox.y1; ++y) {
        uint8_t* cell = m_subMask +
            (static_cast<size_t>(y) * static_cast<size_t>(m_width) +
             static_cast<size_t>(bbox.x0)) * static_cast<size_t>(kCount);
        const int bytes = (bbox.x1 - bbox.x0 + 1) * kCount;
        for (int i = 0; i < bytes; ++i) cell[i] = 0;
    }
}

void Rasterizer::rasterizeArcSegmentMask(float ax, float ay, float bx, float by,
                                         float halfWidth, const BBox& clip) {
    const float vx = bx - ax;
    const float vy = by - ay;
    const float len2 = vx * vx + vy * vy;
    const float invLen2 = len2 > 1e-12f ? 1.0f / len2 : 0.0f;
    // Each pixel is split into N x N sub-samples. Each sub-sample gets a
    // linear coverage ramp: full coverage within (halfWidth - h/2) of the
    // segment centreline, zero beyond (halfWidth + h/2), linear in between.
    // Max (union) over arcs per sub-sample, then averaged over the N*N
    // sub-samples per pixel. This approximates resvg's per-pixel area
    // coverage for stroked paths.
    const int N = m_arcSamplesPerAxis;
    const int kCount = N * N;
    const float kCell = 1.0f / static_cast<float>(N);
    const float kHalfCell = kCell * 0.5f;
    const float fullDist = halfWidth - kHalfCell;
    const float fullDist2 = fullDist > 0.0f ? fullDist * fullDist : 0.0f;
    const float zeroDist = halfWidth + kHalfCell;
    const float zeroDist2 = zeroDist * zeroDist;
    const float kSlope = 1.0f / (zeroDist - fullDist);
    const float pad = halfWidth + 1.0f;
    const float minx = (ax < bx ? ax : bx) - pad;
    const float maxx = (ax > bx ? ax : bx) + pad;
    const float miny = (ay < by ? ay : by) - pad;
    const float maxy = (ay > by ? ay : by) + pad;

    int x0 = static_cast<int>(floorf_(minx));
    int x1 = static_cast<int>(ceilf_(maxx)) - 1;
    int y0 = static_cast<int>(floorf_(miny));
    int y1 = static_cast<int>(ceilf_(maxy)) - 1;
    if (x0 < clip.x0) x0 = clip.x0;
    if (y0 < clip.y0) y0 = clip.y0;
    if (x1 > clip.x1) x1 = clip.x1;
    if (y1 > clip.y1) y1 = clip.y1;
    if (x0 > x1 || y0 > y1) return;

    for (int y = y0; y <= y1; ++y) {
        const float cy = static_cast<float>(y) + 0.5f;
        for (int x = x0; x <= x1; ++x) {
            const float cx = static_cast<float>(x) + 0.5f;
            float t = ((cx - ax) * vx + (cy - ay) * vy) * invLen2;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            const float cdx = cx - (ax + t * vx);
            const float cdy = cy - (ay + t * vy);
            const float centerD2 = cdx * cdx + cdy * cdy;
            if (centerD2 > zeroDist2 + 2.0f * zeroDist + 1.0f) continue;
            uint8_t* cell = m_subMask +
                (static_cast<size_t>(y) * static_cast<size_t>(m_width) +
                 static_cast<size_t>(x)) * static_cast<size_t>(kCount);
            int si = 0;
            for (int sy = 0; sy < N; ++sy) {
                const float py = cy +
                    ((static_cast<float>(sy) + 0.5f) * kCell - 0.5f);
                for (int sx = 0; sx < N; ++sx, ++si) {
                    const float px = cx +
                        ((static_cast<float>(sx) + 0.5f) * kCell - 0.5f);
                    float st = ((px - ax) * vx + (py - ay) * vy) * invLen2;
                    if (st < 0.0f) st = 0.0f;
                    if (st > 1.0f) st = 1.0f;
                    const float dx = px - (ax + st * vx);
                    const float dy = py - (ay + st * vy);
                    const float dist2 = dx * dx + dy * dy;
                    uint8_t q;
                    if (dist2 <= fullDist2) {
                        q = 255;
                    } else if (dist2 >= zeroDist2) {
                        q = 0;
                    } else {
                        const float dist = sqrtf_(dist2);
                        const float cov = (zeroDist - dist) * kSlope;
                        q = static_cast<uint8_t>(clamp01(cov) * 255.0f + 0.5f);
                    }
                    if (q > cell[si]) cell[si] = q;
                }
            }
        }
    }
}

void Rasterizer::compositeArcMask(const BBox& bbox, float opacity) {
    if (bbox.empty || opacity <= 0.0f) return;
    if (opacity > 1.0f) opacity = 1.0f;
    const int kCount = m_arcSamplesPerAxis * m_arcSamplesPerAxis;
    const float invTotal = 1.0f / (255.0f * static_cast<float>(kCount));
    for (int y = bbox.y0; y <= bbox.y1; ++y) {
        const size_t rowOffset = static_cast<size_t>(y) * static_cast<size_t>(m_width);
        const uint8_t* cell = m_subMask +
            (rowOffset + static_cast<size_t>(bbox.x0)) * static_cast<size_t>(kCount);
        for (int x = bbox.x0; x <= bbox.x1; ++x, cell += kCount) {
            int sum = 0;
            for (int i = 0; i < kCount; ++i) sum += static_cast<int>(cell[i]);
            if (sum == 0) continue;
            whiteOver(static_cast<int>(rowOffset) + x,
                      opacity * (static_cast<float>(sum) * invTotal));
        }
    }
}

bool Rasterizer::rasterizeArcMask(const ArcSpec& spec, bool back, bool clearMask,
                                  BBox& clip) {
    clip.empty = true;
    const double opacityD = clamp(spec.opacity, 0.0, 1.0);
    if (opacityD <= 0.0) return false;
    arcRender(spec.seed, spec.t, m_scale, opacityD, m_arcRender);
    if (m_arcRender.opacity <= 0.0) return false;
    const int count = m_arcRender.count;
    const float halfWidth = static_cast<float>(m_arcRender.width) * 0.5f;
    if (halfWidth <= 0.0f || count < 2) return false;

    const uint8_t wantedSide = back ? 1 : 0;
    float minx = 1e30f;
    float miny = 1e30f;
    float maxx = -1e30f;
    float maxy = -1e30f;
    bool any = false;
    for (int i = 0; i < count; ++i) {
        if (m_arcRender.side[i] != wantedSide) continue;
        const float sx = m_cx + static_cast<float>(m_arcRender.points[i].x);
        const float sy = m_cy + static_cast<float>(m_arcRender.points[i].y);
        if (sx < minx) minx = sx;
        if (sx > maxx) maxx = sx;
        if (sy < miny) miny = sy;
        if (sy > maxy) maxy = sy;
        any = true;
    }
    if (!any) return false;

    const float pad = halfWidth + 0.75f;
    int bx0 = static_cast<int>(floorf_(minx - pad));
    int bx1 = static_cast<int>(ceilf_(maxx + pad)) - 1;
    int by0 = static_cast<int>(floorf_(miny - pad));
    int by1 = static_cast<int>(ceilf_(maxy + pad)) - 1;
    if (bx0 < 0) bx0 = 0;
    if (by0 < 0) by0 = 0;
    if (bx1 >= m_width) bx1 = m_width - 1;
    if (by1 >= m_height) by1 = m_height - 1;
    if (bx0 > bx1 || by0 > by1) return false;

    clip.x0 = bx0;
    clip.y0 = by0;
    clip.x1 = bx1;
    clip.y1 = by1;
    clip.empty = false;
    if (clearMask) clearSubMask(clip);

    // Stroke each contiguous same-side run as a round-capped polyline. A run
    // of a single point is only a moveto subpath in SVG, which is not stroked
    // (Bloub's arcRender emits a fresh M at every side switch).
    int i = 0;
    while (i < count) {
        if (m_arcRender.side[i] != wantedSide) {
            ++i;
            continue;
        }
        int j = i + 1;
        while (j < count && m_arcRender.side[j] == wantedSide) ++j;
        if (j - i >= 2) {
            float ax = m_cx + static_cast<float>(m_arcRender.points[i].x);
            float ay = m_cy + static_cast<float>(m_arcRender.points[i].y);
            for (int k = i + 1; k < j; ++k) {
                const float bx = m_cx + static_cast<float>(m_arcRender.points[k].x);
                const float by = m_cy + static_cast<float>(m_arcRender.points[k].y);
                rasterizeArcSegmentMask(ax, ay, bx, by, halfWidth, clip);
                ax = bx;
                ay = by;
            }
        }
        i = j;
    }
    return true;
}

void Rasterizer::drawArcLayer(const BotFrame& frame, bool back) {
    // Every arc is white. Opaque arcs are unioned as a sub-sampled signed
    // coverage field (max over arcs at each of four per-pixel subsamples),
    // then averaged and composited once. This gives correct union coverage
    // both where rings run parallel/overlap and where they cross. Fading arcs
    // keep their per-path opacity and are composited separately first.
    for (int ai = 0; ai < frame.arcCount; ++ai) {
        const ArcSpec& spec = frame.arcs[ai];
        const double opacityD = clamp(spec.opacity, 0.0, 1.0);
        if (opacityD <= 0.0 || opacityD >= 0.9999) continue;
        BBox clip;
        if (rasterizeArcMask(spec, back, true, clip)) {
            compositeArcMask(clip, clamp01(static_cast<float>(opacityD)));
        }
    }

    BBox unionClip{0, 0, 0, 0, true};
    bool cleared = false;
    for (int ai = 0; ai < frame.arcCount; ++ai) {
        const ArcSpec& spec = frame.arcs[ai];
        const double opacityD = clamp(spec.opacity, 0.0, 1.0);
        if (opacityD < 0.9999) continue;
        if (!cleared) {
            BBox full{0, 0, m_width - 1, m_height - 1, false};
            clearSubMask(full);
            cleared = true;
        }
        BBox clip;
        if (!rasterizeArcMask(spec, back, false, clip)) continue;
        if (unionClip.empty) {
            unionClip = clip;
        } else {
            if (clip.x0 < unionClip.x0) unionClip.x0 = clip.x0;
            if (clip.y0 < unionClip.y0) unionClip.y0 = clip.y0;
            if (clip.x1 > unionClip.x1) unionClip.x1 = clip.x1;
            if (clip.y1 > unionClip.y1) unionClip.y1 = clip.y1;
        }
    }
    if (!unionClip.empty) {
        compositeArcMask(unionClip, 1.0f);
    }
}

// ------------------------------------------------------------------ render

void Rasterizer::render(const BotFrame& frame, double scale) {
    m_scale = scale;
    clearAccum();

    // Back halves of arcs, before the body.
    drawArcLayer(frame, true);

    // Burst particles sit behind the body core.
    if (frame.dotsBehind) {
        for (int i = 0; i < frame.dotCount; ++i) {
            drawDot(frame.dots[i]);
        }
    }

    // Opaque body backing + white masked body (eyes and notch carved out).
    drawBody(frame);

    // Front dots.
    if (!frame.dotsBehind) {
        for (int i = 0; i < frame.dotCount; ++i) {
            drawDot(frame.dots[i]);
        }
    }

    // Notification pastille.
    drawNotification(frame);

    // Front halves of arcs, over the body.
    drawArcLayer(frame, false);
}

bool Rasterizer::pixelWhite(int x, int y) const {
    if (x < 0 || x >= m_width || y < 0 || y >= m_height) return false;
    const int v = static_cast<int>(m_accum[y * m_width + x]);
    const int threshold = static_cast<int>(kBayer8[y & 7][x & 7]);
    return v * 64 > 255 * threshold + 127;
}

void Rasterizer::writeRgb565(uint16_t* dst, int dstStride,
                             uint16_t white, uint16_t black) const {
    for (int y = 0; y < m_height; ++y) {
        uint16_t* row = dst + static_cast<size_t>(y) * static_cast<size_t>(dstStride);
        for (int x = 0; x < m_width; ++x) {
            row[x] = pixelWhite(x, y) ? white : black;
        }
    }
}

void Rasterizer::setArcSamplesPerAxis(int n) {
    if (n < 1) n = 1;
    if (n > kMaxArcSamplesPerAxis) n = kMaxArcSamplesPerAxis;
    m_arcSamplesPerAxis = n;
}

}  // namespace bloub

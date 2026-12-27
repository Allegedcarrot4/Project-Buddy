#ifndef BLOUB_TYPES_H
#define BLOUB_TYPES_H

#include <stdint.h>

namespace bloub {

constexpr int kProfileSamples = 64;
// Bloub uses unbounded arrays for dots/arcs. With circle shapes a single state
// produces at most 5 dots / 6 arcs; frozen composites of interrupted morphs add
// the two sides together. Entries at or below the frame filter threshold can
// never become visible again, so blendPose() prunes them (using the same >0.01
// threshold as sample()) to keep these capacities bounded without changing any
// rendered frame.
constexpr int kMaxDots = 16;
constexpr int kMaxArcs = 24;
constexpr int kArcSamples = 64;  // segments per arc; 65 points are produced
constexpr int kArcPoints = kArcSamples + 1;
constexpr int kMaxBlinks = 1024;

constexpr double kShapeMorph = 0.45;
constexpr double kLookMorph = 0.24;
constexpr double kMinBlock = 0.6;  // max morph over the catalog (orbit)
constexpr double kFrameAlphaFilter = 0.01;
constexpr double kFrameDotRadiusFilter = 0.0005;

struct Point {
    double x;
    double y;
};

// Enumerations follow Bloub's catalogue order. String names are the exact ids
// from Bloub's source so the bench console and simulator share the vocabulary.
enum class StateId : uint8_t {
    Idle = 0,
    Thinking,
    Wink,
    Wide,
    Alert,
    Notify,
    Exclaim,
    Sleep,
    Egg,
    Hexagon,
    Play,
    Orbit,
    Burst,
    Comet,
    Swirl,
    Count
};

enum class ExpressionId : uint8_t {
    Neutre = 0,
    Attentif,
    Surpris,
    Excite,
    Heureux,
    Hilare,
    Colere,
    Triste,
    Effraye,
    Mefiant,
    Confus,
    Curieux,
    Fier,
    Timide,
    Blase,
    Somnolent,
    Count
};

enum class DotShape : uint8_t {
    Circle = 0,
    Tear = 1
};

struct HeadGaze {
    double yaw;
    double pitch;
    double roll;
};

struct EyeCfg {
    double w;
    double h;
    double open;
    double tilt;  // degrees; positive = top of the capsule leans right
};

struct BotExpression {
    ExpressionId id;
    HeadGaze gaze;
    double split;
    EyeCfg eyes[2];
};

struct Silhouette {
    double radii[kProfileSamples];
    double rot;  // radians
    double cx;
    double cy;
    double sx;
    double sy;
};

struct DotRender {
    double x;
    double y;
    double r;
    double opacity;
    DotShape shape;
    double rot;  // degrees, used by shaped dots
    bool hasDepth;
    double depth;
};

struct ArcSeed {
    double a;
    double k;
    double tilt;
    double speed;
    double phase;
    double sweep;
    double hue;
    double hueSpan;
    double width;
    double cx;
    double cy;
};

struct ArcSpec {
    ArcSeed seed;
    double t;
    double opacity;
};

// Complete description of one pose before rasterisation. Coordinates are in
// units of the ball radius unless noted otherwise.
struct Pose {
    Silhouette sil;
    double offX;
    double offY;
    HeadGaze gaze;
    double split;
    EyeCfg eyes[2];
    double eyeAlpha;
    double bodyAlpha;
    DotRender dots[kMaxDots];
    int dotCount;
    ArcSpec arcs[kMaxArcs];
    int arcCount;
    bool hasNotif;
    double notifX;
    double notifY;
    double notifR;
    double notifNotch;
    bool dotsBehind;
};

struct Look {
    double yaw;
    double pitch;
    double mix;
    double spin;
    double wander;
};

// Rendered eye: matrix entries use the SVG convention x' = a*u + c*v + e,
// y' = b*u + d*v + f. Values are already rounded with r2() like Bloub's engine.
struct RenderedEye {
    double a;
    double b;
    double c;
    double d;
    double e;
    double f;
    double w;      // local capsule width in pixels
    double h;      // local capsule height in pixels
    double alpha;  // depth fade
};

struct ArcRender {
    Point points[kArcPoints];  // viewBox pixels, relative to the ball centre
    uint8_t side[kArcPoints];  // 0 = front, 1 = behind the body
    int count;
    double width;  // pixels
    double opacity;
};

struct BotFrame {
    // Body outline after closedPath(): segment i runs from bodyP[i] through
    // bodyC1[i], bodyC2[i] to bodyP[(i + 1) % 64]. Anchors and controls are all
    // rounded with r2() in viewBox pixels relative to the ball centre.
    Point bodyP[kProfileSamples];
    Point bodyC1[kProfileSamples];
    Point bodyC2[kProfileSamples];

    double bodyAlpha;
    RenderedEye eyes[2];
    int eyeCount;
    DotRender dots[kMaxDots];
    int dotCount;
    bool dotsBehind;
    // Arcs keep their seed and time; arcRender() turns them into front/back
    // polylines on demand so the frame stays compact on the ESP32.
    ArcSpec arcs[kMaxArcs];
    int arcCount;

    bool hasNotif;
    double notifX;
    double notifY;
    double notifR;
    bool hasNotch;
    double notchX;
    double notchY;
    double notchR;
};

struct StateDef {
    StateId id;
    const char* name;
    double duration;
    double minDuration;  // 0 when the catalog defines none
    double morph;
    bool blinkIn;
    bool baseBody;
    bool baseFace;
};

struct CycleBlock {
    StateId state;
    double duration;
};

struct EyePose3 {
    double x;
    double y;
    double a;
    double b;
    double c;
    double d;
    double depth;
};

}  // namespace bloub

#endif  // BLOUB_TYPES_H

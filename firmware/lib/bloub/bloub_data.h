#ifndef BLOUB_DATA_H
#define BLOUB_DATA_H

#include "bloub_math.h"
#include "bloub_types.h"

namespace bloub {

// Catalog metadata.
const StateDef& stateDef(StateId id);
const char* stateName(StateId id);
bool stateIdFromName(const char* name, StateId& out);
int stateIndex(StateId id);

const BotExpression& expression(ExpressionId id);
const char* expressionName(ExpressionId id);
bool expressionIdFromName(const char* name, ExpressionId& out);

double statePoseSeconds(StateId id);
const StateId* sequenceOrder();  // 14 catalog states
int sequenceCount();

// Geometry helpers.
double radiusAtAngle(const double* radii, double angle);
void eyePoses(const HeadGaze& gaze, double scale, double split, EyePose3 out[2]);
double blinkScale(double lid);

struct Liveliness {
    double dYaw;
    double dPitch;
    double dRoll;
    double lid;
    double driftX;
    double driftY;
    double breath;
};

void liveliness(double t, double wander, bool blink, Liveliness& out);

// Raw pose of a state at local time t (seconds). Does not apply expression,
// look, liveliness or transitions.
void statePose(StateId id, double t, Pose& out);

// Decor tables / rendering primitives. Each accessor initialises static tables
// on first use; no heap allocation is involved.
const ArcSeed* ringSeeds();
int ringSeedCount();
const ArcSeed* swooshSeeds();
int swooshSeedCount();
const ArcSeed* cometRibbonSeeds();
int cometRibbonSeedCount();
int particles(double t, DotRender out[5]);
void arcRender(const ArcSeed& seed, double t, double scale, double opacity, ArcRender& out);
const Point* tearPolygon();
int tearPolygonCount();

// Default measured cycle.
const CycleBlock* defaultCycleBlocks();
int defaultCycleCount();
double totalDuration(const CycleBlock* blocks, int count);
double offsetOf(const CycleBlock* blocks, int count, int index);
void blockAt(const CycleBlock* blocks, int count, double t, int& index, double& elapsed);
double clampDuration(StateId state, double seconds);
double minDurationOf(StateId state);

}  // namespace bloub

#endif  // BLOUB_DATA_H

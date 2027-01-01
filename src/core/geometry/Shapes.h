#pragma once
#include <vector>

#include "geometry/Outline.h"

namespace wakesim {

inline constexpr float kCircleDiameter = 0.125f;
inline constexpr int   kCircleSides = 128;
inline constexpr float kSquareSide = 0.125f;
inline constexpr float kAirfoilChord = 0.25f;
inline constexpr int   kAirfoilPointsPerSide = 100;
inline constexpr float kNacaThickness = 0.12f;
inline constexpr int   kArcPieces = 24;

// centroid-centred, ccw
Outline circleOutline();
Outline squareOutline();
Outline airfoilOutline();
// uncentred, leading edge at origin
Outline naca0012Raw(float chord);
// half thickness at x
float nacaHalfThickness(float x, float t);

enum class Connector { Line, ArcLeft, ArcRight };

// both endpoints exact
void flattenConnector(Vec2 p0, Vec2 p1, Connector c, std::vector<Vec2>& out);
std::vector<Vec2> flattenConnector(Vec2 p0, Vec2 p1, Connector c);

}

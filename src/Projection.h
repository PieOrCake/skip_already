#pragma once
#include "mumble/Mumble.h"
#include "imgui.h"
#include <cmath>

// Projects a world-space point to screen coordinates using MumbleLink camera data.
// fovY: vertical field of view in radians (from Mumble Identity).
// Returns false if the point is behind the camera; outScreen is only valid on true.
inline bool WorldToScreen(
    const Vector3& worldPos,
    const Mumble::Data& mumble,
    float fovY,
    float screenW, float screenH,
    ImVec2& outScreen)
{
    // Normalise camera forward vector
    float fx = mumble.CameraFront.X;
    float fy = mumble.CameraFront.Y;
    float fz = mumble.CameraFront.Z;
    float flen = sqrtf(fx*fx + fy*fy + fz*fz);
    if (flen < 1e-5f) return false;
    fx /= flen; fy /= flen; fz /= flen;

    // Camera up (CameraTop, approximately unit)
    float tx = mumble.CameraTop.X;
    float ty = mumble.CameraTop.Y;
    float tz = mumble.CameraTop.Z;

    // Right = normalize(cross(CameraFront, CameraTop)) — GW2 is left-handed
    float rx = fy*tz - fz*ty;
    float ry = fz*tx - fx*tz;
    float rz = fx*ty - fy*tx;
    float rlen = sqrtf(rx*rx + ry*ry + rz*rz);
    if (rlen < 1e-5f) return false;
    rx /= rlen; ry /= rlen; rz /= rlen;

    // Corrected up = cross(CameraFront, right)
    float ux = fy*rz - fz*ry;
    float uy = fz*rx - fx*rz;
    float uz = fx*ry - fy*rx;

    // Vector from camera to world point
    float dx = worldPos.X - mumble.CameraPosition.X;
    float dy = worldPos.Y - mumble.CameraPosition.Y;
    float dz = worldPos.Z - mumble.CameraPosition.Z;

    // Camera-space components
    float vx =  rx*dx + ry*dy + rz*dz;  // right
    float vy =  ux*dx + uy*dy + uz*dz;  // up
    float vz = -(fx*dx + fy*dy + fz*dz); // depth: negative = in front of camera

    if (vz >= 0.0f) return false; // behind the camera plane

    float depth   = -vz;
    float tanHalf = tanf(fovY * 0.5f);
    float aspect  = screenW / screenH;

    float ndcX = vx / (depth * tanHalf * aspect);
    float ndcY = vy / (depth * tanHalf);

    outScreen.x = (ndcX + 1.0f) * 0.5f * screenW;
    outScreen.y = (1.0f - ndcY) * 0.5f * screenH;
    return true;
}

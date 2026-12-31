// WargusHD 4.x OpenGL ES 3.0 relight passes
#pragma once

struct SDL_Renderer;
struct SDL_Texture;

namespace relight {

class DisplayList;

// Runs the 6-stage relight pipeline over the recorded DisplayList into WorldRT.
// Calls SDL_RenderFlush and restores OpenGL state before returning to SDL.
bool RenderWorldPasses(SDL_Renderer *renderer, SDL_Texture *worldRt, const DisplayList &list,
                       int width, int height);

void SetTimeOfDay(float sunX, float sunY, float sunZ, float sunR, float sunG, float sunB);

struct ShipTilt {
    float pitch = 0.0f;
    float roll = 0.0f;
    float height = 0.0f;
};

ShipTilt ComputeShipWaveTilt(float worldX, float worldY, float length, float width, float timeSec);

} // namespace relight

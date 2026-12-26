#pragma once
struct GoalBackgroundCameraData;
namespace jakcraft {
void beginFrame();
bool canCapture();
bool prepareDraw();
void capture(const GoalBackgroundCameraData&);
void draw(unsigned framebuffer, int width, int height, int samples);
}

#pragma once
#include "timer.h"

typedef struct {
    Timer timer;
    int frameCount;
} Animation;

static inline Animation Animation_Create(void) {
    return (Animation){.timer = Timer_Create(0), .frameCount = 0};
}

static inline Animation Animation_CreateWithFrames(int frameCount, float length) {
    return (Animation){.timer = Timer_Create(length), .frameCount = frameCount};
}

static inline float Animation_GetLength(const Animation *self) {
    return Timer_GetLength(&self->timer);
}

static inline int Animation_CurrentFrame(const Animation *self) {
    float elapsed = Timer_GetTime(&self->timer);
    float length = Timer_GetLength(&self->timer);
    if (self->frameCount <= 0) return 0;
    if (length <= 0.0f) return 0;
    int frame = (int)((elapsed / length) * self->frameCount);
    if (frame >= self->frameCount) frame = self->frameCount - 1;
    if (frame < 0) frame = 0;
    return frame;
}

static inline void Animation_Step(Animation *self, float deltaTime) {
    Timer_Step(&self->timer, deltaTime);
}

static inline int Animation_IsDone(const Animation *self) {
    return Timer_IsTimeout(&self->timer);
}

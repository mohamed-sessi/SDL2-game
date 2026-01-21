#pragma once

typedef struct {
    float length;
    float time;
    int timeout;
} Timer;

static inline Timer Timer_Create(float length) {
    return (Timer){.length = length, .time = 0, .timeout = 0};
}

static inline int Timer_Step(Timer *self, float deltaTime) {
    self->time += deltaTime;
    if (self->time >= self->length) {
        self->time -= self->length;
        self->timeout = 1;
        return 1;
    }
    return 0;
}

static inline int Timer_IsTimeout(const Timer *self) {
    return self->timeout;
}

static inline float Timer_GetTime(const Timer *self) {
    return self->time;
}

static inline float Timer_GetLength(const Timer *self) {
    return self->length;
}

static inline void Timer_Reset(Timer *self) {
    self->time = 0;
    self->timeout = 0;
}
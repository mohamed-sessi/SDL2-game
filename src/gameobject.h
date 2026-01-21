//gameobject.h
#pragma once
#include <SDL2/SDL.h>
#include "animation.h"

/* Simple 2D vector for C */
typedef struct {
    float x;
    float y;
} Vec2;

static inline Vec2 Vec2_Create(float x, float y) {
    return (Vec2){x, y};
}

typedef enum {
    PLAYER_STATE_IDLE,
    PLAYER_STATE_RUNNING,
    PLAYER_STATE_JUMPING
} PlayerState;

typedef enum {
    BULLET_STATE_MOVING,
    BULLET_STATE_COLLIDING,
    BULLET_STATE_INACTIVE
} BulletState;

typedef enum {
    ENEMY_STATE_SHAMBLING,
    ENEMY_STATE_DAMAGED,
    ENEMY_STATE_DEAD
} EnemyState;

typedef struct {
    PlayerState state;
    Timer weaponTimer;
    int jumpCount;  // For double jump
    int healthPoints;  // Player health
    Timer damageTimer;  // Damage cooldown
} PlayerData;

typedef struct {
    int dummy;
} LevelData;

typedef struct {
    EnemyState state;
    Timer damageTimer;
    int healthPoints;
} EnemyData;

typedef struct {
    BulletState state;
} BulletData;

typedef union {
    PlayerData player;
    LevelData level;
    EnemyData enemy;
    BulletData bullet;
} ObjectData;

typedef enum {
    OBJECT_TYPE_PLAYER,
    OBJECT_TYPE_LEVEL,
    OBJECT_TYPE_ENEMY,
    OBJECT_TYPE_BULLET
} ObjectType;

typedef struct {
    ObjectType type;
    ObjectData data;
    Vec2 position;
    Vec2 velocity;
    Vec2 acceleration;
    float direction;
    float maxSpeedX;
    Animation *animations;
    int animationsCount;
    int currentAnimation;
    SDL_Texture *texture;
    int dynamic;
    int grounded;
    SDL_Rect collider;
    Timer flashTimer;
    int shouldFlash;
    int spriteFrame;
} GameObject;

static inline GameObject GameObject_Create(void) {
    GameObject obj = {0};
    obj.type = OBJECT_TYPE_LEVEL;
    obj.direction = 1;
    obj.maxSpeedX = 0;
    obj.position = Vec2_Create(0, 0);
    obj.velocity = Vec2_Create(0, 0);
    obj.acceleration = Vec2_Create(0, 0);
    obj.currentAnimation = -1;
    obj.texture = NULL;
    obj.dynamic = 0;
    obj.grounded = 0;
    obj.collider = (SDL_Rect){0, 0, 0, 0};
    obj.flashTimer = Timer_Create(0.05f);
    obj.shouldFlash = 0;
    obj.spriteFrame = 1;
    obj.animationsCount = 0;
    obj.animations = NULL;
    return obj;
}

static inline void GameObject_Destroy(GameObject *obj) {
    if (obj->animations) {
        free(obj->animations);
    }
}
#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_render.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

// Key

#include "gameobject.h"

/* Constants */
#define LAYER_IDX_LEVEL 0
#define LAYER_IDX_CHARACTERS 1
#define MAP_ROWS 5
#define MAP_COLS 50
#define TILE_SIZE 32
#define MAX_OBJECTS 256
#define MAX_TEXTURES 32
#define MAX_ANIMATIONS 32
#define MAX_AUDIO_BUFFERS 16

/* Animation indices */
#define ANIM_PLAYER_IDLE 0
#define ANIM_PLAYER_RUN 1
#define ANIM_PLAYER_SLIDE 2
#define ANIM_PLAYER_SHOOT 3
#define ANIM_PLAYER_SLIDE_SHOOT 4
#define ANIM_BULLET_MOVING 0
#define ANIM_BULLET_HIT 1
#define ANIM_ENEMY 0
#define ANIM_ENEMY_HIT 1
#define ANIM_ENEMY_DIE 2

typedef struct
{
    SDL_Window *window;
    SDL_Renderer *renderer;
    int width, height, logW, logH;
    const Uint8 *keys;
    int fullscreen;
} SDLState;

typedef struct
{
    GameObject layers[2][MAX_OBJECTS];
    int layerCounts[2];
    GameObject backgroundTiles[MAX_OBJECTS];
    int bgTileCount;
    GameObject foregroundTiles[MAX_OBJECTS];
    int fgTileCount;
    GameObject bullets[MAX_OBJECTS];
    int bulletCount;
    int playerIndex;
    SDL_Rect mapViewport;
    float bg2Scroll, bg3Scroll, bg4Scroll;
    int debugMode;
    int gameOver; // flag set when player dies
} GameState;

typedef struct
{
    SDL_Texture *textures[MAX_TEXTURES];
    int textureCount;
    SDL_Texture *texIdle, *texRun, *texBrick, *texGrass, *texGround, *texPanel;
    SDL_Texture *texSlide, *texBg1, *texBg2, *texBg3, *texBg4, *texBullet, *texBulletHit;
    SDL_Texture *texShoot, *texRunShoot, *texSlideShoot, *texEnemy, *texEnemyHit, *texEnemyDie;

    Animation playerAnims[5];
    Animation bulletAnims[2];
    Animation enemyAnims[3];

    Mix_Chunk *audioBuffers[MAX_AUDIO_BUFFERS];
    int audioBufferCount;
    Mix_Chunk *audioShoot, *audioShootHit, *audioEnemyHit;
    Mix_Music *musicMain;
} Resources;

/* Forward declarations */
int initialize(SDLState *state);
void cleanup(SDLState *state);
void drawObject(const SDLState *state, GameState *gs, GameObject *obj,
                float width, float height, float deltaTime);
void update_gameobject(const SDLState *state, GameState *gs, Resources *res, GameObject *obj, float deltaTime);
void createTiles(const SDLState *state, GameState *gs, const Resources *res);
int intersectAABB(const SDL_Rect *a, const SDL_Rect *b, float *overlapX, float *overlapY);
void checkCollision(const SDLState *state, GameState *gs, Resources *res,
                    GameObject *a, GameObject *b, float deltaTime);
void handleKeyInput(const SDLState *state, GameState *gs, GameObject *obj,
                    SDL_Scancode key, int keyDown);
void drawParalaxBackground(SDL_Renderer *renderer, SDL_Texture *texture,
                           float xVelocity, float *scrollPos, float scrollFactor, float deltaTime);

/* Utility functions for vector math */
static inline float vec2_length(float x, float y)
{
    return sqrtf(x * x + y * y);
}

static inline void vec2_normalize(float *x, float *y)
{
    float len = vec2_length(*x, *y);
    if (len > 0)
    {
        *x /= len;
        *y /= len;
    }
}

/* Texture loading */
SDL_Texture *loadTexture(SDL_Renderer *renderer, const char *filepath, Resources *res)
{
    SDL_Surface *surface = IMG_Load(filepath);

    if (!surface)
    {
        printf("Failed to load image via SDL_image: %s. SDL_image Error: %s\n", filepath, IMG_GetError());
        fflush(stdout);
        return NULL;
    }
    // Mix_PlayChannel(-1, res->audioShoot, 0);
    
    SDL_Texture *tex = SDL_CreateTextureFromSurface(renderer, surface);
    if (!tex)
    {
        printf("Failed to create texture from: %s. SDL Error: %s\n", filepath, SDL_GetError());
        SDL_FreeSurface(surface); // Cleaning the load-bearing surface
        fflush(stdout);
        return NULL;
    }

    if (res->textureCount < MAX_TEXTURES)
    {
        res->textures[res->textureCount++] = tex;
    }

    SDL_FreeSurface(surface); 
    printf("Loaded texture: %s (via SDL_image)\n", filepath);
    fflush(stdout);

    return tex;
}



Mix_Chunk *loadAudio(const char *filepath, Resources *res)
{
    Mix_Chunk *audio = Mix_LoadWAV(filepath);
    if (audio && res->audioBufferCount < MAX_AUDIO_BUFFERS)
    {
        res->audioBuffers[res->audioBufferCount++] = audio;
    }
    return audio;
}

Mix_Music *loadMusic(const char *filepath)
{
    return Mix_LoadMUS(filepath);
}

/* Resources loading */
void resources_load(Resources *res, SDLState *state)
{
    /* Initialize animations */
    res->playerAnims[ANIM_PLAYER_IDLE] = Animation_CreateWithFrames(8, 1.6f);
    res->playerAnims[ANIM_PLAYER_RUN] = Animation_CreateWithFrames(4, 0.5f);
    res->playerAnims[ANIM_PLAYER_SLIDE] = Animation_CreateWithFrames(1, 1.0f);
    res->playerAnims[ANIM_PLAYER_SHOOT] = Animation_CreateWithFrames(4, 0.5f);
    res->playerAnims[ANIM_PLAYER_SLIDE_SHOOT] = Animation_CreateWithFrames(4, 0.5f);

    res->bulletAnims[ANIM_BULLET_MOVING] = Animation_CreateWithFrames(4, 0.05f);
    res->bulletAnims[ANIM_BULLET_HIT] = Animation_CreateWithFrames(4, 0.15f);

    res->enemyAnims[ANIM_ENEMY] = Animation_CreateWithFrames(8, 1.0f);
    res->enemyAnims[ANIM_ENEMY_HIT] = Animation_CreateWithFrames(8, 1.0f);
    res->enemyAnims[ANIM_ENEMY_DIE] = Animation_CreateWithFrames(18, 2.0f);

    /* Load textures */
    res->texIdle = loadTexture(state->renderer, "data/idle.png", res);
    res->texRun = loadTexture(state->renderer, "data/run.png", res);
    res->texSlide = loadTexture(state->renderer, "data/slide.png", res);
    res->texBrick = loadTexture(state->renderer, "data/tiles/brick.png", res);
    res->texGrass = loadTexture(state->renderer, "data/tiles/grass.png", res);
    res->texGround = loadTexture(state->renderer, "data/tiles/ground.png", res);
    res->texPanel = loadTexture(state->renderer, "data/tiles/panel.png", res);
    res->texBg1 = loadTexture(state->renderer, "data/bg/bg_layer1.png", res);
    res->texBg2 = loadTexture(state->renderer, "data/bg/bg_layer2.png", res);
    res->texBg3 = loadTexture(state->renderer, "data/bg/bg_layer3.png", res);
    res->texBg4 = loadTexture(state->renderer, "data/bg/bg_layer4.png", res);
    res->texBullet = loadTexture(state->renderer, "data/bullet.png", res);
    res->texBulletHit = loadTexture(state->renderer, "data/bullet_hit.png", res);
    res->texShoot = loadTexture(state->renderer, "data/shoot.png", res);
    res->texRunShoot = loadTexture(state->renderer, "data/shoot_run.png", res);
    res->texSlideShoot = loadTexture(state->renderer, "data/slide_shoot.png", res);
    res->texEnemy = loadTexture(state->renderer, "data/enemy.png", res);
    res->texEnemyHit = loadTexture(state->renderer, "data/enemy_hit.png", res);
    res->texEnemyDie = loadTexture(state->renderer, "data/enemy_die.png", res);

    /* Load audio - disabled */
    res->audioShoot = loadAudio("data/audio/shoot.wav", res);
    res->audioShootHit = loadAudio("data/audio/wall_hit.wav", res);
    res->audioEnemyHit = loadAudio("data/audio/monster_die.wav", res);
    res->musicMain = loadMusic("data/audio/Juhani Junkala [Retro Game Music Pack] Level 1.mp3");
}

void resources_unload(Resources *res)
{
    for (int i = 0; i < res->textureCount; i++)
    {
        SDL_DestroyTexture(res->textures[i]);
    }
    // Audio cleanup disabled
    for (int i = 0; i < res->audioBufferCount; i++)
    {
        Mix_FreeChunk(res->audioBuffers[i]);
    }
    if (res->musicMain)
    {
        Mix_FreeMusic(res->musicMain);
    }
}

int initialize(SDLState *state)
{
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) < 0)
    {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Error", "Error initializing SDL2", NULL);
        return 0;
    }

    state->window = SDL_CreateWindow("SDL2 Game (C)", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                     state->width, state->height, SDL_WINDOW_RESIZABLE);
    if (!state->window)
    {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Error", "Error creating window", NULL);
        return 0;
    }

    state->renderer = SDL_CreateRenderer(state->window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!state->renderer)
    {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Error", "Error creating renderer", NULL);
        cleanup(state);
        return 0;
    }

    // Audio initialization disabled
    if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048) < 0)
    {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Error", "Error creating audio device", NULL);
        cleanup(state);
        return 0;
    }

    SDL_SetWindowFullscreen(state->window, state->fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    state->keys = SDL_GetKeyboardState(NULL);

    return 1;
}

void cleanup(SDLState *state)
{
    if (state->renderer)
        SDL_DestroyRenderer(state->renderer);
    if (state->window)
        SDL_DestroyWindow(state->window);
    Mix_CloseAudio();
    SDL_Quit();
}

GameObject *gamestate_get_player(GameState *gs)
{
    if (gs->playerIndex >= 0 && gs->playerIndex < gs->layerCounts[LAYER_IDX_CHARACTERS])
    {
        return &gs->layers[LAYER_IDX_CHARACTERS][gs->playerIndex];
    }
    return NULL;
}

void drawHearts(SDL_Renderer *renderer, int healthPoints)
{
    // Compute hearts: 100 HP == 3 hearts. Use +32 so small positive HP rounds down correctly.
    int hearts = (healthPoints + 32) / 33;
    if (hearts > 3)
        hearts = 3;
    if (hearts < 0)
        hearts = 0;

    SDL_Rect heartRect = {10, 10, 24, 24};
    for (int i = 0; i < 3; i++)
    {
        if (i < hearts)
        {
            SDL_SetRenderDrawColor(renderer, 255, 0, 0, 255);
        }
        else
        {
            SDL_SetRenderDrawColor(renderer, 60, 60, 60, 255);
        }

        for (int a = 0; a < 360; a += 10)
        {
            float rad1 = a * 3.14159f / 180.0f;
            float rad2 = (a + 10) * 3.14159f / 180.0f;
            int x1 = heartRect.x + 12 + (int)(8 * cosf(rad1));
            int y1 = heartRect.y + 12 + (int)(8 * sinf(rad1));
            int x2 = heartRect.x + 12 + (int)(8 * cosf(rad2));
            int y2 = heartRect.y + 12 + (int)(8 * sinf(rad2));
            SDL_RenderDrawLine(renderer, x1, y1, x2, y2);
        }
        heartRect.x += 30;
    }
}

void drawObject(const SDLState *state, GameState *gs, GameObject *obj,
                float width, float height, float deltaTime)
{
    if (!obj || !obj->texture)
        return; // Skip if no object or texture
    if (obj->currentAnimation >= 0 && obj->currentAnimation >= obj->animationsCount)
    {
        obj->currentAnimation = -1; // Reset invalid animation
    }

    float srcX = obj->currentAnimation != -1
                     ? Animation_CurrentFrame(&obj->animations[obj->currentAnimation]) * width
                     : (obj->spriteFrame - 1) * width;

    SDL_Rect src = {
        .x = (int)srcX,
        .y = 0,
        .w = (int)width,
        .h = (int)height};

    SDL_Rect dst = {
        .x = (int)(obj->position.x - gs->mapViewport.x),
        .y = (int)obj->position.y,
        .w = (int)width,
        .h = (int)height};

    SDL_RendererFlip flipMode = obj->direction == -1 ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE;
    if (!obj->shouldFlash)
    {
        SDL_RenderCopyEx(state->renderer, obj->texture, &src, &dst, 0, NULL, flipMode);
    }
    else
    {
        SDL_SetTextureColorMod(obj->texture, 255, 128, 128);
        SDL_RenderCopyEx(state->renderer, obj->texture, &src, &dst, 0, NULL, flipMode);
        SDL_SetTextureColorMod(obj->texture, 255, 255, 255);

        if (Timer_Step(&obj->flashTimer, deltaTime))
        {
            obj->shouldFlash = 0;
        }
    }

    if (gs->debugMode)
    {
        SDL_Rect rectA = {
            .x = (int)(obj->position.x + obj->collider.x - gs->mapViewport.x),
            .y = (int)(obj->position.y + obj->collider.y),
            .w = obj->collider.w,
            .h = obj->collider.h};
        SDL_SetRenderDrawBlendMode(state->renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(state->renderer, 255, 0, 0, 150);
        SDL_RenderFillRect(state->renderer, &rectA);

        SDL_Rect sensor = {
            .x = (int)(obj->position.x + obj->collider.x - gs->mapViewport.x),
            .y = (int)(obj->position.y + obj->collider.y + obj->collider.h),
            .w = obj->collider.w,
            .h = 1};
        SDL_SetRenderDrawColor(state->renderer, 0, 0, 255, 150);
        SDL_RenderFillRect(state->renderer, &sensor);

        SDL_SetRenderDrawBlendMode(state->renderer, SDL_BLENDMODE_NONE);
    }
}

int intersectAABB(const SDL_Rect *a, const SDL_Rect *b, float *overlapX, float *overlapY)
{
    float minXA = a->x, maxXA = a->x + a->w;
    float minYA = a->y, maxYA = a->y + a->h;
    float minXB = b->x, maxXB = b->x + b->w;
    float minYB = b->y, maxYB = b->y + b->h;

    if ((minXA < maxXB && maxXA > minXB) && (minYA <= maxYB && maxYA >= minYB))
    {
        *overlapX = (maxXA - minXB < maxXB - minXA) ? maxXA - minXB : maxXB - minXA;
        *overlapY = (maxYA - minYB < maxYB - minYA) ? maxYA - minYB : maxYB - minYA;
        return 1;
    }
    return 0;
}

void collisionResponse(const SDLState *state, GameState *gs, Resources *res,
                       const SDL_Rect *rectA, const SDL_Rect *rectB, float overlapX, float overlapY,
                       GameObject *objA, GameObject *objB, float deltaTime)
{

    if (objA->type == OBJECT_TYPE_PLAYER)
    {
        if (objB->type == OBJECT_TYPE_LEVEL)
        {
            if (overlapX < overlapY)
            {
                if (objA->position.x < objB->position.x)
                {
                    objA->position.x -= overlapX;
                }
                else
                {
                    objA->position.x += overlapX;
                }
                objA->velocity.x = 0;
            }
            else
            {
                if (objA->position.y < objB->position.y)
                {
                    objA->position.y -= overlapY;
                    objA->grounded = 1;
                }
                else
                {
                    objA->position.y += overlapY;
                }
                objA->velocity.y = 0;
            }
        }
        else if (objB->type == OBJECT_TYPE_ENEMY)
        {
            if (objB->data.enemy.state != ENEMY_STATE_DEAD)
            {
                float prevVelX = objA->velocity.x;
                float prevVelY = objA->velocity.y;

                // Player takes damage from enemy (with cooldown to prevent rapid damage)
                if (Timer_IsTimeout(&objA->data.player.damageTimer))
                {
                    objA->data.player.healthPoints -= 33; // 3 hits = 1 heart (100 HP = 3 hearts)
                    if (objA->data.player.healthPoints < 0)
                        objA->data.player.healthPoints = 0;
                    Timer_Reset(&objA->data.player.damageTimer);
                }
                objA->shouldFlash = 1;
                Timer_Reset(&objA->flashTimer);

                if (overlapX < overlapY)
                {
                    if (objA->position.x < objB->position.x)
                    {
                        objA->position.x -= overlapX;
                    }
                    else
                    {
                        objA->position.x += overlapX;
                    }
                    objA->velocity.x = 0;
                }
                else
                {
                    if (objA->position.y < objB->position.y)
                    {
                        objA->position.y -= overlapY;
                        objA->grounded = 1;
                    }
                    else
                    {
                        objA->position.y += overlapY;
                    }
                    objA->velocity.y = 0;
                }

                objA->velocity.x = -prevVelX;
                objA->velocity.y = -prevVelY;
            }
        }
    }
    else if (objA->type == OBJECT_TYPE_BULLET)
    {
        int passthrough = 0;
        if (objA->data.bullet.state == BULLET_STATE_MOVING)
        {
            if (objB->type == OBJECT_TYPE_LEVEL)
            {
                Mix_PlayChannel(-1, res->audioShootHit, 0);
            }
            else if (objB->type == OBJECT_TYPE_ENEMY)
            {
                EnemyData *d = &objB->data.enemy;
                if (d->state != ENEMY_STATE_DEAD)
                {
                    objB->direction = -objA->direction;
                    objB->shouldFlash = 1;
                    Timer_Reset(&objB->flashTimer);
                    objB->texture = res->texEnemyHit;
                    objB->currentAnimation = ANIM_ENEMY_HIT;
                    d->state = ENEMY_STATE_DAMAGED;
                    d->healthPoints -= 10;
                    printf("Bullet hit enemy, enemy HP=%d\n", d->healthPoints);
                    fflush(stdout);
                    if (d->healthPoints <= 0)
                    {
                        d->state = ENEMY_STATE_DEAD;
                        objB->texture = res->texEnemyDie;
                        objB->currentAnimation = ANIM_ENEMY_DIE;
                    }
                    Mix_PlayChannel(-1, res->audioEnemyHit, 0);
                }
                else
                {
                    passthrough = 1;
                }
            }

            if (!passthrough)
            {
                if (overlapX < overlapY)
                {
                    if (objA->position.x < objB->position.x)
                    {
                        objA->position.x -= overlapX;
                    }
                    else
                    {
                        objA->position.x += overlapX;
                    }
                }
                else
                {
                    if (objA->position.y < objB->position.y)
                    {
                        objA->position.y -= overlapY;
                    }
                    else
                    {
                        objA->position.y += overlapY;
                    }
                }
                objA->velocity.x = 0;
                objA->velocity.y = 0;
                objA->data.bullet.state = BULLET_STATE_COLLIDING;
                objA->texture = res->texBulletHit;
                objA->currentAnimation = ANIM_BULLET_HIT;
            }
        }
    }
    else if (objA->type == OBJECT_TYPE_ENEMY)
    {
        if (overlapX < overlapY)
        {
            if (objA->position.x < objB->position.x)
            {
                objA->position.x -= overlapX;
            }
            else
            {
                objA->position.x += overlapX;
            }
            objA->velocity.x = 0;
        }
        else
        {
            if (objA->position.y < objB->position.y)
            {
                objA->position.y -= overlapY;
                objA->grounded = 1;
            }
            else
            {
                objA->position.y += overlapY;
            }
            objA->velocity.y = 0;
        }
    }
}

void checkCollision(const SDLState *state, GameState *gs, Resources *res,
                    GameObject *a, GameObject *b, float deltaTime)
{
    SDL_Rect rectA = {
        .x = (int)(a->position.x + a->collider.x),
        .y = (int)(a->position.y + a->collider.y),
        .w = a->collider.w,
        .h = a->collider.h};
    SDL_Rect rectB = {
        .x = (int)(b->position.x + b->collider.x),
        .y = (int)(b->position.y + b->collider.y),
        .w = b->collider.w,
        .h = b->collider.h};

    float overlapX = 0, overlapY = 0;
    if (intersectAABB(&rectA, &rectB, &overlapX, &overlapY))
    {
        collisionResponse(state, gs, res, &rectA, &rectB, overlapX, overlapY, a, b, deltaTime);
    }
}

void update_gameobject(const SDLState *state, GameState *gs, Resources *res, GameObject *obj, float deltaTime)
{
    if (!obj)
        return; // Safety check

    if (obj->currentAnimation != -1 && obj->currentAnimation < obj->animationsCount)
    {
        Animation_Step(&obj->animations[obj->currentAnimation], deltaTime);
    }

    if (obj->dynamic && !obj->grounded)
    {
        obj->velocity.y += 500 * deltaTime;
    }

    float currentDirection = 0;

    if (obj->type == OBJECT_TYPE_PLAYER)
    {
        if (state->keys[SDL_SCANCODE_J])
        {
            currentDirection -= 1;
        }
        if (state->keys[SDL_SCANCODE_L])
        {
            currentDirection += 1;
        }
        Timer *weaponTimer = &obj->data.player.weaponTimer;
        Timer_Step(weaponTimer, deltaTime);
        Timer_Step(&obj->data.player.damageTimer, deltaTime); // Update damage cooldown

        if (state->keys[SDL_SCANCODE_K])
        {
            SDL_Texture *shootTex = (obj->data.player.state == PLAYER_STATE_RUNNING) ? res->texRunShoot : res->texShoot;
            if (shootTex)
                obj->texture = shootTex;

            if (Timer_IsTimeout(weaponTimer))
            {
                Timer_Reset(weaponTimer);

                if (gs->bulletCount < MAX_OBJECTS - 1)
                { // Safety check
                    GameObject bullet = GameObject_Create();
                    bullet.data.bullet.state = BULLET_STATE_MOVING;
                    bullet.type = OBJECT_TYPE_BULLET;
                    bullet.direction = obj->direction;
                    bullet.texture = res->texBullet;
                    bullet.currentAnimation = ANIM_BULLET_MOVING;
                    bullet.collider = (SDL_Rect){0, 0, 16, 16}; // Fixed bullet size

                    int yVariation = 40;
                    float yVelocity = (rand() % yVariation) - yVariation / 2.0f;
                    bullet.velocity.x = obj->velocity.x + 600.0f * obj->direction;
                    bullet.velocity.y = yVelocity;
                    bullet.maxSpeedX = 1000.0f;

                    // Allocate and initialize bullet animations
                    if (bullet.animationsCount < 2)
                    {
                        bullet.animations = malloc(2 * sizeof(Animation));
                        bullet.animationsCount = 2;
                    }
                    bullet.animations[0] = res->bulletAnims[0];
                    bullet.animations[1] = res->bulletAnims[1];

                    float left = 4, right = 24;
                    float t = (obj->direction + 1) / 2.0f;
                    float xOffset = left + right * t;
                    bullet.position.x = obj->position.x + xOffset;
                    // Spawn bullet vertically centered on player's collider
                    bullet.position.y = obj->position.y + obj->collider.y + (obj->collider.h / 2) - (bullet.collider.h / 2);

                    int foundInactive = 0;
                    for (int i = 0; i < gs->bulletCount; i++)
                    {
                        if (gs->bullets[i].data.bullet.state == BULLET_STATE_INACTIVE)
                        {
                            foundInactive = 1;
                            gs->bullets[i] = bullet;
                            break;
                        }
                    }
                    if (!foundInactive)
                    {
                        gs->bullets[gs->bulletCount++] = bullet;
                    }

                    Mix_PlayChannel(-1, res->audioShoot, 0);
                }
            }
        }

        switch (obj->data.player.state)
        {
        case PLAYER_STATE_IDLE:
            if (currentDirection)
            {
                obj->data.player.state = PLAYER_STATE_RUNNING;
            }
            else
            {
                if (obj->velocity.x)
                {
                    float factor = obj->velocity.x > 0 ? -1.5f : 1.5f;
                    float amount = factor * 300 * deltaTime;
                    if (fabsf(obj->velocity.x) < fabsf(amount))
                    {
                        obj->velocity.x = 0;
                    }
                    else
                    {
                        obj->velocity.x += amount;
                    }
                }
            }
            obj->texture = res->texIdle;
            obj->currentAnimation = ANIM_PLAYER_IDLE;
            break;

        case PLAYER_STATE_RUNNING:
            if (!currentDirection)
            {
                obj->data.player.state = PLAYER_STATE_IDLE;
            }
            if (obj->velocity.x * obj->direction < 0 && obj->grounded)
            {
                obj->texture = res->texSlide;
                obj->currentAnimation = ANIM_PLAYER_SLIDE;
            }
            else
            {
                obj->texture = res->texRun;
                obj->currentAnimation = ANIM_PLAYER_RUN;
            }
            break;

        case PLAYER_STATE_JUMPING:
            obj->texture = res->texRun;
            obj->currentAnimation = ANIM_PLAYER_RUN;
            break;
        }
    }
    else if (obj->type == OBJECT_TYPE_BULLET)
    {
        switch (obj->data.bullet.state)
        {
        case BULLET_STATE_MOVING:
            if (obj->position.x - gs->mapViewport.x < 0 ||
                obj->position.x - gs->mapViewport.x > state->logW ||
                obj->position.y - gs->mapViewport.y < 0 ||
                obj->position.y - gs->mapViewport.y > state->logH)
            {
                obj->data.bullet.state = BULLET_STATE_INACTIVE;
            }
            break;
        case BULLET_STATE_COLLIDING:
            if (obj->currentAnimation != -1 && Animation_IsDone(&obj->animations[obj->currentAnimation]))
            {
                obj->data.bullet.state = BULLET_STATE_INACTIVE;
            }
            break;
        default:
            break;
        }
    }
    else if (obj->type == OBJECT_TYPE_ENEMY)
    {
        EnemyData *d = &obj->data.enemy;
        switch (d->state)
        {
        case ENEMY_STATE_SHAMBLING:
        {
            float playerDirX = gamestate_get_player(gs)->position.x - obj->position.x;
            float playerDirY = gamestate_get_player(gs)->position.y - obj->position.y;
            float dist = vec2_length(playerDirX, playerDirY);

            if (dist < 100)
            {
                currentDirection = playerDirX < 0 ? -1 : 1;
                obj->acceleration.x = 30;
                obj->acceleration.y = 0;
            }
            else
            {
                obj->acceleration.x = 0;
                obj->acceleration.y = 0;
                obj->velocity.x = 0;
            }
            break;
        }
        case ENEMY_STATE_DAMAGED:
            if (Timer_Step(&d->damageTimer, deltaTime))
            {
                d->state = ENEMY_STATE_SHAMBLING;
                obj->texture = res->texEnemy;
                obj->currentAnimation = ANIM_ENEMY;
            }
            break;
        case ENEMY_STATE_DEAD:
            obj->velocity.x = 0;
            if (obj->currentAnimation != -1 && Animation_IsDone(&obj->animations[obj->currentAnimation]))
            {
                obj->currentAnimation = -1;
                obj->spriteFrame = 18;
            }
            break;
        }
    }

    if (currentDirection)
    {
        obj->direction = currentDirection;
    }

    obj->velocity.x += currentDirection * 300 * deltaTime;
    if (fabsf(obj->velocity.x) > obj->maxSpeedX)
    {
        obj->velocity.x = currentDirection * obj->maxSpeedX;
    }

    obj->position.x += obj->velocity.x * deltaTime;
    obj->position.y += obj->velocity.y * deltaTime;

    int wasGrounded = obj->grounded;
    obj->grounded = 0;

    for (int layer = 0; layer < 2; layer++)
    {
        for (int i = 0; i < gs->layerCounts[layer]; i++)
        {
            if (&gs->layers[layer][i] != obj)
            {
                checkCollision(state, gs, res, obj, &gs->layers[layer][i], deltaTime);
            }
        }
    }

    if (obj->grounded && !wasGrounded && obj->type == OBJECT_TYPE_PLAYER)
    {
        obj->data.player.state = PLAYER_STATE_RUNNING;
        obj->data.player.jumpCount = 0; // Reset jump count when grounded
    }
}

void handleKeyInput(const SDLState *state, GameState *gs, GameObject *obj,
                    SDL_Scancode key, int keyDown)
{
    if (obj->type != OBJECT_TYPE_PLAYER)
        return;

    const float JUMP_FORCE = -200.0f;

    if (key == SDL_SCANCODE_I && keyDown)
    {
        if (obj->grounded)
        {
            // First jump
            obj->data.player.state = PLAYER_STATE_JUMPING;
            obj->velocity.y = JUMP_FORCE;
            obj->data.player.jumpCount = 1;
        }
        else if (obj->data.player.jumpCount == 1)
        {
            // Double jump
            obj->velocity.y = JUMP_FORCE;
            obj->data.player.jumpCount = 2;
        }
    }
}

void drawParalaxBackground(SDL_Renderer *renderer, SDL_Texture *texture,
                           float xVelocity, float *scrollPos, float scrollFactor, float deltaTime)
{
    if (!texture)
        return; // Skip if texture not loaded

    int texW, texH;
    SDL_QueryTexture(texture, NULL, NULL, &texW, &texH);

    *scrollPos -= xVelocity * scrollFactor * deltaTime;
    if (*scrollPos <= -texW)
    {
        *scrollPos = 0;
    }

    SDL_Rect dst1 = {
        .x = (int)(*scrollPos),
        .y = 30,
        .w = texW * 2,
        .h = texH};

    SDL_Rect dst2 = {
        .x = (int)(*scrollPos) + texW * 2,
        .y = 30,
        .w = texW,
        .h = texH};

    SDL_RenderCopy(renderer, texture, NULL, &dst1);
    SDL_RenderCopy(renderer, texture, NULL, &dst2);
}

void createTiles(const SDLState *state, GameState *gs, const Resources *res)
{
    short map[MAP_ROWS][MAP_COLS] = {
        {4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 2, 2, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 2, 2, 0, 3, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 3, 3, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 2, 0, 0, 2, 2, 2, 2, 0, 2, 2, 2, 0, 0, 3, 2, 2, 2, 2, 0, 0, 2, 0, 0, 0, 0, 0, 2, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 2, 0, 2, 2, 0, 0, 0, 3, 0, 0, 3, 0, 2, 2, 2, 2, 2, 0, 0, 2, 2, 0, 3, 0, 0, 3, 0, 2, 3, 3, 3, 0, 2, 0, 3, 3, 0, 0, 3, 0, 3, 0, 3, 0, 0, 0, 3},
        {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}};

    short background[MAP_ROWS][MAP_COLS] = {
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 6, 6, 6, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 6, 6, 0, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 6, 6, 6, 6, 6, 6, 6, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0, 6, 6, 6, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}};

    short foreground[MAP_ROWS][MAP_COLS] = {
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {5, 5, 5, 5, 5, 5, 5, 0, 0, 0, 0, 0, 0, 0, 0, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}};

    for (int r = 0; r < MAP_ROWS; r++)
    {
        for (int c = 0; c < MAP_COLS; c++)
        {
            GameObject obj = GameObject_Create();
            obj.position.x = c * TILE_SIZE;
            obj.position.y = state->logH - (MAP_ROWS - r) * TILE_SIZE;
            obj.collider = (SDL_Rect){0, 0, TILE_SIZE, TILE_SIZE};

            switch (map[r][c])
            {
            case 1:
                obj.type = OBJECT_TYPE_LEVEL;
                obj.texture = (SDL_Texture *)res->texGround;
                if (gs->layerCounts[LAYER_IDX_LEVEL] < MAX_OBJECTS)
                {
                    gs->layers[LAYER_IDX_LEVEL][gs->layerCounts[LAYER_IDX_LEVEL]++] = obj;
                }
                break;
            case 2:
                obj.type = OBJECT_TYPE_LEVEL;
                obj.texture = (SDL_Texture *)res->texPanel;
                if (gs->layerCounts[LAYER_IDX_LEVEL] < MAX_OBJECTS)
                {
                    gs->layers[LAYER_IDX_LEVEL][gs->layerCounts[LAYER_IDX_LEVEL]++] = obj;
                }
                break;
            case 3:
            {
                obj.type = OBJECT_TYPE_ENEMY;
                obj.texture = (SDL_Texture *)res->texEnemy;
                obj.data.enemy.state = ENEMY_STATE_SHAMBLING;
                obj.data.enemy.damageTimer = Timer_Create(0.5f);
                obj.data.enemy.healthPoints = 100;
                obj.currentAnimation = ANIM_ENEMY;
                obj.collider = (SDL_Rect){10, 4, 12, 28};
                obj.maxSpeedX = 15;
                obj.dynamic = 1;

                if (obj.animationsCount < 3)
                {
                    obj.animations = malloc(3 * sizeof(Animation));
                    obj.animationsCount = 3;
                    obj.animations[0] = res->enemyAnims[0];
                    obj.animations[1] = res->enemyAnims[1];
                    obj.animations[2] = res->enemyAnims[2];
                }

                if (gs->layerCounts[LAYER_IDX_CHARACTERS] < MAX_OBJECTS)
                {
                    gs->layers[LAYER_IDX_CHARACTERS][gs->layerCounts[LAYER_IDX_CHARACTERS]++] = obj;
                }
                break;
            }
            case 4:
            {
                obj.type = OBJECT_TYPE_PLAYER;
                obj.texture = (SDL_Texture *)res->texIdle;
                obj.data.player.state = PLAYER_STATE_IDLE;
                obj.data.player.weaponTimer = Timer_Create(0.1f);
                obj.data.player.damageTimer = Timer_Create(0.5f); // 0.5s cooldown between damage
                obj.data.player.jumpCount = 0;                    // Initialize jump counter
                obj.data.player.healthPoints = 100;               // Initialize health
                obj.currentAnimation = ANIM_PLAYER_IDLE;
                obj.acceleration.x = 300;
                obj.maxSpeedX = 100;
                obj.dynamic = 1;
                obj.collider = (SDL_Rect){11, 6, 10, 26};

                if (obj.animationsCount < 5)
                {
                    obj.animations = malloc(5 * sizeof(Animation));
                    obj.animationsCount = 5;
                    for (int i = 0; i < 5; i++)
                    {
                        obj.animations[i] = res->playerAnims[i];
                    }
                }

                if (gs->layerCounts[LAYER_IDX_CHARACTERS] < MAX_OBJECTS)
                {
                    gs->playerIndex = gs->layerCounts[LAYER_IDX_CHARACTERS];
                    gs->layers[LAYER_IDX_CHARACTERS][gs->layerCounts[LAYER_IDX_CHARACTERS]++] = obj;
                }
                break;
            }
            case 5:
                obj.type = OBJECT_TYPE_LEVEL;
                obj.texture = (SDL_Texture *)res->texGrass;
                if (gs->fgTileCount < MAX_OBJECTS)
                {
                    gs->foregroundTiles[gs->fgTileCount++] = obj;
                }
                break;
            case 6:
                obj.type = OBJECT_TYPE_LEVEL;
                obj.texture = (SDL_Texture *)res->texBrick;
                if (gs->bgTileCount < MAX_OBJECTS)
                {
                    gs->backgroundTiles[gs->bgTileCount++] = obj;
                }
                break;
            }
        }
    }
}

int main(int argc, char *argv[])
{
    SDLState state = {0};
    state.width = 1280;
    state.height = 640;
    state.logW = 640;
    state.logH = 320;
    state.fullscreen = 0;

    if (!initialize(&state))
    {
        return 1;
    }

    Resources res = {0};
    resources_load(&res, &state);

    GameState gs = {0};
    gs.playerIndex = -1;
    gs.mapViewport = (SDL_Rect){0, 0, state.logW, state.logH};
    gs.bg2Scroll = gs.bg3Scroll = gs.bg4Scroll = 0;
    gs.debugMode = 0;

    createTiles(&state, &gs, &res);

    uint32_t prevTime = SDL_GetTicks();
    Mix_PlayMusic(res.musicMain, -1);

    int running = 1;
    while (running)
    {
        uint32_t nowTime = SDL_GetTicks();
        float deltaTime = (nowTime - prevTime) / 1000.0f;

        SDL_Event event = {0};
        while (SDL_PollEvent(&event))
        {
            switch (event.type)
            {
            case SDL_QUIT:
                running = 0;
                break;
            case SDL_WINDOWEVENT:
                if (event.window.event == SDL_WINDOWEVENT_RESIZED)
                {
                    state.width = event.window.data1;
                    state.height = event.window.data2;
                }
                break;
            case SDL_MOUSEBUTTONDOWN:
                if (gs.gameOver && event.button.button == SDL_BUTTON_LEFT)
                {
                    int mx = event.button.x;
                    int my = event.button.y;
                    int boxX = state.width / 2 - 160;
                    int boxY = state.height / 2 - 36;
                    int boxW = 320;
                    int boxH = 72;
                    SDL_Rect btnRetry = {boxX + 20, boxY + boxH - 44, 120, 32};
                    SDL_Rect btnQuit = {boxX + boxW - 20 - 120, boxY + boxH - 44, 120, 32};
                    if (mx >= btnRetry.x && mx <= btnRetry.x + btnRetry.w && my >= btnRetry.y && my <= btnRetry.y + btnRetry.h)
                    {
                        // Restart
                        gs = (GameState){0};
                        gs.playerIndex = -1;
                        gs.mapViewport = (SDL_Rect){0, 0, state.logW, state.logH};
                        gs.bg2Scroll = gs.bg3Scroll = gs.bg4Scroll = 0;
                        gs.debugMode = 0;
                        gs.gameOver = 0;
                        createTiles(&state, &gs, &res);
                        prevTime = SDL_GetTicks();
                        printf("Game restarted (mouse)\n");
                        fflush(stdout);
                    }
                    else if (mx >= btnQuit.x && mx <= btnQuit.x + btnQuit.w && my >= btnQuit.y && my <= btnQuit.y + btnQuit.h)
                    {
                        running = 0;
                    }
                }
                break;
            case SDL_KEYDOWN:
                if (gs.gameOver)
                {
                    if (event.key.keysym.scancode == SDL_SCANCODE_R)
                    {
                        // Restart: reset game state and recreate tiles
                        gs = (GameState){0};
                        gs.playerIndex = -1;
                        gs.mapViewport = (SDL_Rect){0, 0, state.logW, state.logH};
                        gs.bg2Scroll = gs.bg3Scroll = gs.bg4Scroll = 0;
                        gs.debugMode = 0;
                        gs.gameOver = 0;
                        createTiles(&state, &gs, &res);
                        prevTime = SDL_GetTicks();
                        printf("Game restarted\n");
                        fflush(stdout);
                    }
                    else if (event.key.keysym.scancode == SDL_SCANCODE_ESCAPE)
                    {
                        running = 0;
                    }
                }
                else
                {
                    if (gamestate_get_player(&gs))
                    {
                        handleKeyInput(&state, &gs, gamestate_get_player(&gs), event.key.keysym.scancode, 1);
                    }
                }
                break;
            case SDL_KEYUP:
            {
                if (gamestate_get_player(&gs))
                {
                    handleKeyInput(&state, &gs, gamestate_get_player(&gs), event.key.keysym.scancode, 0);
                }
                if (event.key.keysym.scancode == SDL_SCANCODE_F12)
                {
                    gs.debugMode = !gs.debugMode;
                }
                else if (event.key.keysym.scancode == SDL_SCANCODE_F11)
                {
                    state.fullscreen = !state.fullscreen;
                    SDL_SetWindowFullscreen(state.window, state.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
                }
                break;
            }
            }
        }

        if (!gs.gameOver)
        {
            for (int layer = 0; layer < 2; layer++)
            {
                for (int i = 0; i < gs.layerCounts[layer]; i++)
                {
                    update_gameobject(&state, &gs, &res, &gs.layers[layer][i], deltaTime);
                }
            }

            for (int i = 0; i < gs.bulletCount; i++)
            {
                update_gameobject(&state, &gs, &res, &gs.bullets[i], deltaTime);

                // Check bullet collision with enemies
                if (gs.bullets[i].data.bullet.state == BULLET_STATE_MOVING)
                {
                    for (int layer = 0; layer < 2; layer++)
                    {
                        for (int j = 0; j < gs.layerCounts[layer]; j++)
                        {
                            if (gs.layers[layer][j].type == OBJECT_TYPE_ENEMY)
                            {
                                checkCollision(&state, &gs, &res, &gs.bullets[i], &gs.layers[layer][j], deltaTime);
                            }
                        }
                    }
                }
            }
        }

        GameObject *player = gamestate_get_player(&gs);
        if (player)
        {
            gs.mapViewport.x = (int)(player->position.x - gs.mapViewport.w / 3);
            if (gs.mapViewport.x < 0)
                gs.mapViewport.x = 0;
        }

        SDL_SetRenderDrawColor(state.renderer, 20, 10, 30, 255);
        SDL_RenderClear(state.renderer);

        if (res.texBg1)
            SDL_RenderCopy(state.renderer, res.texBg1, NULL, NULL);
        drawParalaxBackground(state.renderer, res.texBg4, player ? player->velocity.x : 0,
                              &gs.bg4Scroll, 0.075f, deltaTime);
        drawParalaxBackground(state.renderer, res.texBg3, player ? player->velocity.x : 0,
                              &gs.bg3Scroll, 0.150f, deltaTime);
        drawParalaxBackground(state.renderer, res.texBg2, player ? player->velocity.x : 0,
                              &gs.bg2Scroll, 0.3f, deltaTime);

        for (int i = 0; i < gs.bgTileCount; i++)
        {
            if (!gs.backgroundTiles[i].texture)
                continue; // Skip null textures
            SDL_Rect dst = {
                .x = (int)(gs.backgroundTiles[i].position.x - gs.mapViewport.x),
                .y = (int)gs.backgroundTiles[i].position.y,
                .w = 32,
                .h = 32};
            SDL_RenderCopy(state.renderer, gs.backgroundTiles[i].texture, NULL, &dst);
        }

        for (int layer = 0; layer < 2; layer++)
        {
            for (int i = 0; i < gs.layerCounts[layer]; i++)
            {
                drawObject(&state, &gs, &gs.layers[layer][i], TILE_SIZE, TILE_SIZE, deltaTime);
            }
        }

        for (int i = 0; i < gs.bulletCount; i++)
        {
            if (gs.bullets[i].data.bullet.state != BULLET_STATE_INACTIVE)
            {
                drawObject(&state, &gs, &gs.bullets[i], gs.bullets[i].collider.w, gs.bullets[i].collider.h, deltaTime);
            }
        }

        for (int i = 0; i < gs.fgTileCount; i++)
        {
            if (!gs.foregroundTiles[i].texture)
                continue; // Skip null textures
            SDL_Rect dst = {
                .x = (int)(gs.foregroundTiles[i].position.x - gs.mapViewport.x),
                .y = (int)gs.foregroundTiles[i].position.y,
                .w = 32,
                .h = 32};
            SDL_RenderCopy(state.renderer, gs.foregroundTiles[i].texture, NULL, &dst);
        }

        // Draw health hearts
        if (player)
        {
            drawHearts(state.renderer, player->data.player.healthPoints);
            // Set game over flag when health reaches zero
            if (player->data.player.healthPoints <= 0 && !gs.gameOver)
            {
                gs.gameOver = 1;
                printf("Game Over! You died. Press R to restart or ESC to quit.\n");
                fflush(stdout);
            }
        }

        // If game over, draw an overlay with simple box (no font available)
        if (gs.gameOver)
        {
            SDL_SetRenderDrawBlendMode(state.renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(state.renderer, 0, 0, 0, 160);
            SDL_Rect full = {0, 0, state.width, state.height};
            SDL_RenderFillRect(state.renderer, &full);

            // Draw dialog box (light background with dark border)
            SDL_SetRenderDrawColor(state.renderer, 240, 240, 240, 230);
            SDL_Rect box = {state.width / 2 - 160, state.height / 2 - 36, 320, 72};
            SDL_RenderFillRect(state.renderer, &box);
            SDL_SetRenderDrawColor(state.renderer, 30, 30, 30, 255);
            SDL_RenderDrawRect(state.renderer, &box);
            // Draw Retry and Quit buttons
            SDL_Rect btnRetry = {box.x + 20, box.y + box.h - 44, 120, 32};
            SDL_Rect btnQuit = {box.x + box.w - 20 - 120, box.y + box.h - 44, 120, 32};

            // Retry button (green)
            SDL_SetRenderDrawColor(state.renderer, 80, 200, 80, 255);
            SDL_RenderFillRect(state.renderer, &btnRetry);
            SDL_SetRenderDrawColor(state.renderer, 0, 0, 0, 255);
            SDL_RenderDrawRect(state.renderer, &btnRetry);

            // Quit button (red)
            SDL_SetRenderDrawColor(state.renderer, 200, 80, 80, 255);
            SDL_RenderFillRect(state.renderer, &btnQuit);
            SDL_SetRenderDrawColor(state.renderer, 0, 0, 0, 255);
            SDL_RenderDrawRect(state.renderer, &btnQuit);

            // Draw simple 'R' and 'Q' glyphs with lines (no TTF)
            // 'R' glyph on Retry
            SDL_SetRenderDrawColor(state.renderer, 0, 0, 0, 255);
            int rx = btnRetry.x + 16;
            int ry = btnRetry.y + 6;
            // vertical
            SDL_RenderDrawLine(state.renderer, rx, ry, rx, ry + 20);
            // top horizontal
            SDL_RenderDrawLine(state.renderer, rx, ry, rx + 10, ry);
            // middle curve approximated by short lines
            SDL_RenderDrawLine(state.renderer, rx + 10, ry, rx + 10, ry + 8);
            SDL_RenderDrawLine(state.renderer, rx, ry + 8, rx + 10, ry + 8);
            // diagonal leg
            SDL_RenderDrawLine(state.renderer, rx, ry + 8, rx + 12, ry + 20);

            // 'Q' glyph on Quit
            int qx = btnQuit.x + 16;
            int qy = btnQuit.y + 6;
            // circle-ish using rectangle and lines
            SDL_Rect qrect = {qx, qy, 12, 12};
            SDL_RenderDrawRect(state.renderer, &qrect);
            // tail
            SDL_RenderDrawLine(state.renderer, qx + 8, qy + 8, qx + 14, qy + 14);
        }

        SDL_RenderPresent(state.renderer);
        prevTime = nowTime;
    }

    resources_unload(&res);
    cleanup(&state);
    return 0;
}

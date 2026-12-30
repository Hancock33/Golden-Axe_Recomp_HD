/* ga_pace.h — keeps the game at 60 frames per second whatever the display does.
 *
 * Each game frame also produces 1/60 s of sound, so the game speed must not follow the
 * display: with vsync at 32 Hz (Remote Desktop) or 50 Hz the sound device would starve.
 * When the game is late, frames are computed but not shown (up to 3 in a row). Pure
 * functions: the current time in ms comes from the caller. */
#ifndef GA_PACE_H
#define GA_PACE_H

#define GA_PACE_FRAME_MS (1000.0 / 60.0)

typedef struct GaPace {
    double next;            /* when the current frame should end (0 = not started) */
    int skipped;            /* frames not shown in a row */
} GaPace;

/* 1 = show this frame, 0 = late: skip it */
static inline int ga_pace_show(GaPace *p, double now)
{
    if (p->next > 0 && now - p->next > GA_PACE_FRAME_MS && p->skipped < 3) {
        p->skipped++;
        return 0;
    }
    p->skipped = 0;
    return 1;
}

/* End of the frame: returns how many ms to wait. */
static inline double ga_pace_end(GaPace *p, double now)
{
    double wait;
    if (p->next <= 0 || now - p->next > 100.0)
        p->next = now;                   /* start, or a long stop (loading, pause) */
    wait = p->next - now;
    p->next += GA_PACE_FRAME_MS;
    /* Forgive a little delay per frame: a 59.94 Hz display then never causes a skipped
     * frame, and the audio rate control absorbs the difference. */
    if (wait < 0)
        p->next += -wait < 0.15 ? -wait : 0.15;
    return wait > 0 ? wait : 0;
}

#endif

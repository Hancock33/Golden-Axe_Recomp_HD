/* ga_quality.h — lowers the HD drawing scale when the machine cannot show every frame.
 *
 * The CPU draws the HD image (4x or 6x) and the GPU enlarges it to the window. On a slow
 * machine a 3x or 2x image at 60 fps looks better than a 4x one with skipped frames.
 *  - down one step after 2 seconds in a row with skipped frames;
 *  - if that does not show more frames (the limit is the display, not the drawing), back to
 *    the previous scale, and no new attempt for a while;
 *  - up one step after 10 good seconds, only if the larger image should fit in the time.
 * Pure functions: times in ms come from the caller. */
#ifndef GA_QUALITY_H
#define GA_QUALITY_H

typedef struct GaQuality {
    int scale;              /* scale in use; 0 = the configured one */
    int top;                /* configured scale the state belongs to */
    double t0, draw;        /* 1 s window: start, drawing time */
    int frames, shown;
    int bad, good;          /* windows in a row */
    int trial;              /* 1 = just went down: did it help? */
    int trial_from;         /* scale before going down */
    double trial_fps;       /* shown per second before going down */
    double hold;            /* no step down before this time */
    double up_at, up_wait;  /* no step up before this time; grows when going up fails */
    double last_up;
} GaQuality;

static inline int ga_quality_step(int s) { return s > 4 ? 4 : s > 2 ? s - 1 : s; }
static inline int ga_quality_scale(const GaQuality *q, int top)
{
    return q->top == top && q->scale > 0 && q->scale < top ? q->scale : top;
}

/* Once per game frame. `hz` = display refresh (0 = unknown). Returns 1 if the scale changed. */
static inline int ga_quality_frame(GaQuality *q, int top, int hz, int shown, double draw_ms,
                                   double now)
{
    double dt = now - q->t0, fps, want, cost;
    int cur, up;
    if (q->top != top) {                    /* start, HD toggled or another setting */
        GaQuality z = {0};
        *q = z;
        q->top = q->scale = top;
        q->up_wait = 10000.0;
        q->t0 = now;
        return 0;
    }
    if (top <= 2) return 0;
    q->frames++; q->shown += shown; q->draw += draw_ms;
    if (dt < 1000.0) return 0;
    fps = q->shown * 1000.0 / dt;
    cost = q->shown ? q->draw / q->shown : 0;
    want = hz > 0 && hz < 60 ? hz : 60;
    /* a stop (loading, pause) or a game not at full speed yet says nothing about drawing */
    up = dt > 1300.0 || q->frames < 45;
    q->t0 = now; q->frames = q->shown = 0; q->draw = 0;
    if (up) { q->bad = 0; return 0; }
    cur = q->scale;
    if (q->trial) {
        if (++q->trial < 3) return 0;       /* the first window has the change itself */
        q->trial = 0; q->bad = 0;
        if (fps < q->trial_fps * 1.1 && fps < want * 0.92) {
            q->scale = q->trial_from;
            q->hold = now + 300000.0;
            return 1;
        }
        return 0;
    }
    if (fps < want * 0.92) {
        q->good = 0;
        if (++q->bad >= 2 && now >= q->hold && ga_quality_step(cur) < cur) {
            if (q->last_up > 0 && now - q->last_up < 30000.0 && q->up_wait < 300000.0)
                q->up_wait *= 2;            /* going up did not last: wait longer */
            q->trial = 1; q->trial_from = cur; q->trial_fps = fps;
            q->scale = ga_quality_step(cur);
            q->up_at = now + q->up_wait;
            q->bad = 0;
            return 1;
        }
        return 0;
    }
    q->bad = 0;
    q->good++;
    if (cur < top && q->good >= 10 && now >= q->up_at) {
        up = cur == 4 ? 6 : cur + 1;
        if (up > top) up = top;
        if (cost * up * up / (cur * cur) < 9.0) {
            q->scale = up; q->last_up = now; q->good = 0;
            return 1;
        }
    }
    return 0;
}

#endif

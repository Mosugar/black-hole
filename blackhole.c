/* A black hole, traced one ray of light at a time.
   Reads a time in seconds on stdin, writes one RGB frame on stdout. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define W 1080
#define H 1200
#define R_IN 2.6f            /* inner edge of the disk (horizon = 1) */
#define R_OUT 13.0f

typedef struct { float x, y, z; } v3;
static v3 V(float x, float y, float z) { v3 r = {x, y, z}; return r; }
static v3 add(v3 a, v3 b) { return V(a.x + b.x, a.y + b.y, a.z + b.z); }
static v3 sub(v3 a, v3 b) { return V(a.x - b.x, a.y - b.y, a.z - b.z); }
static v3 mul(v3 a, float s) { return V(a.x * s, a.y * s, a.z * s); }
static float dot(v3 a, v3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static v3 cross(v3 a, v3 b) {
    return V(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z,
             a.x * b.y - a.y * b.x);
}
static v3 unit(v3 a) { return mul(a, 1.0f / sqrtf(dot(a, a))); }
static float clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float ease(float t, float a, float b) {
    t = clamp01((t - a) / (b - a));
    return t * t * (3 - 2 * t);
}

/* ---------- noise, for the gas ---------- */
static float hash(float x, float y) {
    float h = sinf(x * 127.1f + y * 311.7f) * 43758.5453f;
    return h - floorf(h);
}
static float noise(float x, float y) {
    float ix = floorf(x), iy = floorf(y), fx = x - ix, fy = y - iy;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    float a = hash(ix, iy), b = hash(ix + 1, iy);
    float c = hash(ix, iy + 1), d = hash(ix + 1, iy + 1);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
static float fbm(float x, float y) {
    float s = 0, amp = 0.5f;
    for (int i = 0; i < 5; i++) {
        s += amp * noise(x, y);
        x = x * 2.03f + 17.1f;
        y = y * 2.03f - 9.7f;
        amp *= 0.5f;
    }
    return s;
}

/* ---------- colour of hot gas ---------- */
static v3 heat_color(float k) {
    v3 red = V(0.55f, 0.06f, 0.01f), orange = V(1.0f, 0.42f, 0.08f);
    v3 gold = V(1.0f, 0.82f, 0.52f), blue = V(0.80f, 0.90f, 1.0f);
    if (k < 0.5f) return add(red, mul(sub(orange, red), k * 2));
    if (k < 1.0f) return add(orange, mul(sub(gold, orange), k * 2 - 1));
    return add(gold, mul(sub(blue, gold), clamp01(k - 1)));
}

/* ---------- the accretion disk ---------- */
static v3 disk(v3 p, v3 dir, float t, float *alpha) {
    float r = sqrtf(p.x * p.x + p.z * p.z);
    *alpha = 0;
    if (r < R_IN || r > R_OUT) return V(0, 0, 0);

    /* inner gas orbits faster: the swirl shears into spirals */
    float spin = t * 5.0f * powf(r, -1.5f);
    float c = cosf(spin), s = sinf(spin);
    float qx = p.x * c - p.z * s, qz = p.x * s + p.z * c;
    float gas = fbm(qx * 0.9f, qz * 0.9f);
    gas = 0.25f + 1.1f * gas * gas;

    /* Doppler: gas coming toward us is brighter and bluer */
    v3 flow = unit(V(-p.z, 0, p.x));
    float speed = fminf(sqrtf(0.5f / (r - 1.0f)), 0.7f);
    float g = 1.0f / (1.0f - speed * dot(flow, mul(dir, -1)));
    g *= sqrtf(1 - speed * speed);

    float edge = ease(r, R_IN, R_IN + 0.6f) * (1 - ease(r, 8.0f, R_OUT));
    float hot = powf(R_IN / r, 0.9f) * g;
    *alpha = clamp01(edge * gas * 0.9f);
    return mul(heat_color(hot), 0.9f * edge * gas * powf(g, 2.5f));
}

/* ---------- the sky behind it ---------- */
static v3 sky(v3 d) {
    float u = atan2f(d.z, d.x), w = asinf(fmaxf(-1, fminf(1, d.y)));
    float cx = floorf(u * 160), cy = floorf(w * 160);
    float h = hash(cx, cy);
    v3 col = V(0, 0, 0);
    if (h > 0.985f) {                       /* a star in this cell */
        float fx = u * 160 - cx - 0.5f, fy = w * 160 - cy - 0.5f;
        float b = expf(-(fx * fx + fy * fy) * 40) * (h - 0.985f) * 90;
        col = mul(V(0.8f + 0.2f * h, 0.85f, 1.0f), b);
    }
    float neb = fbm(u * 1.5f + 3, w * 2.5f);
    return add(col, mul(V(0.05f, 0.025f, 0.10f), neb * neb * neb * 0.5f));
}

/* ---------- one ray of light, bent by gravity ---------- */
static v3 trace(v3 p, v3 dir, float t, float glow) {
    v3 col = V(0, 0, 0);
    float keep = 1;
    float h2 = dot(cross(p, dir), cross(p, dir));   /* angular momentum */
    for (int i = 0; i < 500; i++) {
        float r2 = dot(p, p), r = sqrtf(r2);
        if (r < 1.0f) return col;                    /* fell in */
        if (r > 45 && dot(p, dir) > 0)               /* escaped */
            return add(col, mul(sky(dir), keep));
        float dt = fminf(fmaxf(0.07f * r, 0.02f), 1.5f);
        v3 pull = mul(p, -1.5f * h2 / (r2 * r2 * r));
        dir = add(dir, mul(pull, dt));
        v3 next = add(p, mul(dir, dt));
        if (p.y * next.y < 0) {                      /* crossed the disk */
            v3 hit = add(p, mul(sub(next, p), p.y / (p.y - next.y)));
            float a;
            v3 c = disk(hit, unit(dir), t, &a);
            col = add(col, mul(c, keep * a * glow));
            keep *= 1 - a * glow;
            if (keep < 0.02f) return col;
        }
        p = next;
    }
    return col;
}

/* ---------- camera ---------- */
static void render(float t, uint8_t *out) {
    float dist = 32 - 18 * ease(t, 0, 9) - 3 * ease(t, 9, 16);
    float lift = 0.45f - 0.36f * ease(t, 1, 10) + 0.05f * ease(t, 11, 16);
    float turn = 0.6f + t * 0.10f;
    float glow = ease(t, 0.4f, 3.0f);                /* the disk lights up */
    v3 eye = V(dist * cosf(lift) * cosf(turn), dist * sinf(lift),
               dist * cosf(lift) * sinf(turn));
    v3 fwd = unit(mul(eye, -1));
    v3 right = unit(cross(fwd, V(0, 1, 0)));
    v3 up = cross(right, fwd);
    float zoom = 1.25f;

    #pragma omp parallel for schedule(dynamic, 4)
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            float sx = (x + 0.5f - W / 2.0f) / (W / 2.0f);
            float sy = (H / 2.0f - y - 0.5f) / (W / 2.0f);
            v3 dir = unit(add(mul(fwd, zoom),
                              add(mul(right, sx), mul(up, sy))));
            v3 c = trace(eye, dir, t, glow);
            uint8_t *px = out + 3 * (y * W + x);
            float e[3] = {c.x, c.y, c.z};
            for (int k = 0; k < 3; k++) {            /* tone map */
                float v = 1 - expf(-e[k] * 1.4f);
                px[k] = (uint8_t)(255 * powf(clamp01(v), 1 / 2.2f));
            }
        }
    }
}

int main(void) {
    static uint8_t frame[W * H * 3];
    float t;
    while (scanf("%f", &t) == 1) {
        render(t, frame);
        fwrite(frame, 1, sizeof frame, stdout);
        fflush(stdout);
    }
    return 0;
}

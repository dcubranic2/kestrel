#include <cstdlib>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <allegro.h>
#include "effects.h"
#include "debug.h"

/* random float -1..1 and 0..1 */
static float rnd11() { return std::rand() / (float)RAND_MAX * 2.0f - 1.0f; }
static float rnd01() { return std::rand() / (float)RAND_MAX; }

/* random point inside a sphere of radius 1 (not a cube -> round flame) */
static void rnd_sphere(float &x, float &y, float &z)
{
    do {
        x = rnd11(); y = rnd11(); z = rnd11();
    } while (x * x + y * y + z * z > 1.0f);
}

//n->max number of particles alive at the same time
//posx->initial position coord x
//posy->initial position coord y
//posz->initial position coord z
//color->first index of the fire ramp in the 8 bit palette (dark end)
Effects::Effects(int n, float posx, float posy, float posz, int color)
    : dir_x(0), dir_y(0), dir_z(-1),
      speed(9.0f), spread(0.9f), life(0.5f), drag(1.0f), turbulence(2.5f),
      grow(2.2f), nozzle_radius(0.06f), throttle(1.0f), zbuffer(NULL),
      no_of_points(n), ramp_first(color), ramp_len(64),
      m_alive(0), m_emit_acc(0)
{
    init_pos.x = posx;
    init_pos.y = posy;
    init_pos.z = posz;

    points = new data[no_of_points];
    m_vis  = new vis[no_of_points];
    init();
}

Effects::~Effects()
{
    delete[] points;
    delete[] m_vis;
}

int Effects::init()
{
    std::memset(points, 0, sizeof(data) * no_of_points);
    m_alive = 0;
    m_emit_acc = 0;
    return 1;
}

bool Effects::set_direction(float x, float y, float z)
{
    float len2 = x * x + y * y + z * z;
    if (len2 < 1e-12f) return false;              // no direction: keep the old one
    float inv = 1.0f / std::sqrt(len2);           // unit vector = vector / length
    dir_x = x * inv;
    dir_y = y * inv;
    dir_z = z * inv;
    return true;
}

/* create one new particle at the nozzle */
void Effects::emit_one()
{
    if (m_alive >= no_of_points) return;
    data &p = points[m_alive++];

    float rx, ry, rz;
    rnd_sphere(rx, ry, rz);                       // start somewhere inside the nozzle
    p.x = init_pos.x + rx * nozzle_radius;
    p.y = init_pos.y + ry * nozzle_radius;
    p.z = init_pos.z + rz * nozzle_radius;

    float s = speed * throttle * (0.85f + 0.3f * rnd01());   // not all equally fast
    rnd_sphere(rx, ry, rz);                       // new random direction for the spread
    p.vx = dir_x * s + rx * spread;
    p.vy = dir_y * s + ry * spread;
    p.vz = dir_z * s + rz * spread;

    p.age  = 0;
    p.life = life * (0.6f + 0.4f * rnd01());      // varied lifetimes -> ragged flame tip
    p.size = 0.7f + 0.3f * rnd01();
}

int Effects::simulate(float dt)
{
    if (dt > 0.1f) dt = 0.1f;                     // after a pause (debugger) don't jump

    // 1. emit: enough per second to keep the pool full at full throttle
    float rate = no_of_points / life * 0.9f * throttle;      // particles per second
    m_emit_acc += rate * dt;
    while (m_emit_acc >= 1.0f) {
        emit_one();
        m_emit_acc -= 1.0f;
    }

    // 2. move and age
    float keep = 1.0f - drag * dt;                // simple drag
    if (keep < 0) keep = 0;

    for (int i = 0; i < m_alive; ) {
        data &p = points[i];
        p.age += dt;
        if (p.age >= p.life) {                    // dead: move the last one into its slot
            points[i] = points[--m_alive];
            continue;                             // check the moved particle too
        }
        p.vx = p.vx * keep + rnd11() * turbulence * dt;
        p.vy = p.vy * keep + rnd11() * turbulence * dt;
        p.vz = p.vz * keep + rnd11() * turbulence * dt;
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        p.z += p.vz * dt;
        i++;
    }
    return 1;
}

/* one flat-coloured quad, given its 4 screen corners */
static void flat_quad(BITMAP *bmp, float x1, float y1, float x2, float y2,
                      float x3, float y3, float x4, float y4, float z, int c)
{
    V3D_f a = { x1, y1, z, 0, 0, c };
    V3D_f b = { x2, y2, z, 0, 0, c };
    V3D_f d = { x3, y3, z, 0, 0, c };
    V3D_f e = { x4, y4, z, 0, 0, c };
    quad3d_f(bmp, POLYTYPE_FLAT, NULL, &a, &b, &d, &e);
}

int Effects::draw(BITMAP *bmp, MATRIX_f *matrix, int width)
{
    // 1. local -> camera -> screen, keep only particles in front of the camera
    int nvis = 0;
    for (int i = 0; i < m_alive; i++) {
        float xout, yout, zout;
        apply_matrix_f(matrix, points[i].x, points[i].y, points[i].z, &xout, &yout, &zout);
        if (zout < 0.1f) continue;                // behind the camera / too close

        float x, y;
        persp_project_f(xout, yout, zout, &x, &y);
        if (x < -50 || y < -50 || x > bmp->w + 50 || y > bmp->h + 50) continue;

        // hidden behind the ship? the z-buffer holds 1/z of the nearest
        // polygon (0 = nothing), so a bigger value means something is in front
        if (zbuffer) {
            int ix = (int)x, iy = (int)y;
            if (ix >= 0 && iy >= 0 && ix < zbuffer->w && iy < zbuffer->h &&
                ((float *)zbuffer->line[iy])[ix] > 1.0f / zout)
                continue;
        }
        m_vis[nvis].z = zout;  m_vis[nvis].sx = x;  m_vis[nvis].sy = y;  m_vis[nvis].i = i;
        nvis++;
    }

    // 2. painter's order: far particles first, near ones on top
    std::sort(m_vis, m_vis + nvis, [](const vis &a, const vis &b) { return a.z > b.z; });

    // 3. each particle = dim diamond (glow) + bright square (hot core)
    int top = ramp_first + ramp_len - 1;
    for (int k = 0; k < nvis; k++) {
        const data &p = points[m_vis[k].i];
        float t    = p.age / p.life;              // 0 = new, 1 = about to die
        float heat = 1.0f - t;
        heat = heat * std::sqrt(heat);            // cool down fast: most of the
                                                  // flame is orange/red, not white
        int core = ramp_first + (int)(heat * (ramp_len - 1)) + (std::rand() % 5 - 2); // flicker
        int glow = core - ramp_len / 5;           // halo is a bit darker
        if (core > top) core = top;
        if (core < ramp_first) core = ramp_first;
        if (glow < ramp_first) glow = ramp_first;
        if (core == ramp_first) continue;         // black on black: skip

        // size: perspective (width pixels at distance 10) and growth with age
        float r = width * 0.5f * (10.0f / m_vis[k].z) * p.size * (1.0f + (grow - 1.0f) * t);
        if (r < 0.75f) r = 0.75f;
        float x = m_vis[k].sx, y = m_vis[k].sy, z = m_vis[k].z;

        float g = r * 1.6f;                       // glow: diamond (square rotated 45 deg)
        flat_quad(bmp, x, y - g,  x + g, y,  x, y + g,  x - g, y,  z, glow);

        float c = r * 0.6f;                       // core: small square on top
        flat_quad(bmp, x - c, y - c,  x + c, y - c,  x + c, y + c,  x - c, y + c,  z, core);
    }
    return 1;
}

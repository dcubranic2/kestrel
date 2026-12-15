/* effects.h - engine flame particles for one nozzle
 *
 * Particles live in the MODEL space of the ship (same as the nozzle
 * position), so draw() takes the same model*camera matrix as the ship.
 *
 * Colours come from a palette ramp: 'color' is the first (darkest) index,
 * the ramp goes 'ramp_len' entries up to the hottest colour.
 * KESTREL.PCX has its fire ramp at 160..223 -> pass 160.
 */
#ifndef EFFECTS_H
#define EFFECTS_H

#include <allegro.h>

class Effects {
    public:
      // n        -> max number of particles alive at once (pool size)
      // posx/y/z -> nozzle position in model space
      // color    -> first palette index of the fire ramp (dark end)
      Effects(int n, float init_posx, float init_posy, float init_posz, int color);
      ~Effects();

      int init();                                   // clear all particles
      int simulate(float dt);                       // emit + move + age
      int draw(BITMAP *bmp, MATRIX_f *matrix, int width);  // width = particle
                                                    // size in pixels at camera
                                                    // distance 10
      int alive() const { return m_alive; }

      // exhaust direction in model space; any length, it is normalised here
      // (returns false and keeps the old direction for a zero vector)
      bool set_direction(float x, float y, float z);

      // ---- tuning (public, change them after construction) ----
      float dir_x, dir_y, dir_z;   // exhaust direction, unit vector, default 0,0,-1
                                   // (use set_direction() to change it)
      float speed;                 // units per second along dir
      float spread;                // random velocity added (cone width)
      float life;                  // max lifetime in seconds
      float drag;                  // slows particles down (per second)
      float turbulence;            // random wobble while flying
      float grow;                  // size at death = size at birth * grow
      float nozzle_radius;         // particles start inside this disc
      float throttle;              // 0..1 scales emission and speed
      ZBUFFER *zbuffer;            // if set: particles hidden behind the ship
                                   // are skipped (set it to the same zbuffer)

    private:
      Effects(const Effects &) = delete;
      Effects &operator=(const Effects &) = delete;

      void emit_one();

      const int no_of_points;
      V3D_f init_pos;
      int   ramp_first, ramp_len;
      int   m_alive;
      float m_emit_acc;            // fractional particles left over from last frame

      struct data {
        float x, y, z;             // position (model space)
        float vx, vy, vz;          // velocity
        float age;                 // seconds since birth
        float life;                // seconds this particle lives
        float size;                // random size factor 0.7..1.0
      } *points;

      struct vis { float z, sx, sy; int i; } *m_vis;   // draw list, sorted far->near
};

#endif

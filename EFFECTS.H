#include<allegro.h>

class Effects {
    public:
      Effects(int n,float init_posx,float init_posy,float init_posz,int color);
      ~Effects();
      int init();
      int simulate(float dt);
      int draw(BITMAP *,MATRIX_f*,int);

    private:
      const int no_of_points;
      V3D_f init_pos;
      struct data {
        V3D_f vertex;
        float velocity;
        struct {float x,y,z;} direction;
        float age;
        float life; //no of seconds each point(particle) lives
    } *points;
};

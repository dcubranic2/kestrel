#include<cstring>
#include<allegro.h>
#include"effects.h"
#include"debug.h"
//n->number of particels generated around initial pos
//posx->initial position coord x
//posy->initial position coord y
//posz->initial position coord z
//color->initial color index from 8 bit palette
Effects::Effects(int n,float posx,float posy,float posz,int color) :no_of_points(n)
{
    init_pos.x=posx;
    init_pos.y=posy;
    init_pos.z=posz;

    points=(struct data*)std::malloc(sizeof(struct data)*no_of_points);
    std::memset(points,0,sizeof(struct data)*no_of_points);

    srand(time(0));
    for(int i=0;i<no_of_points;i++) {
       points[i].vertex.x = init_pos.x+(rand()/(float)RAND_MAX*2.0f-1.0f)*0.1;
       points[i].vertex.y = init_pos.y+(rand()/(float)RAND_MAX*2.0f-1.0f)*0.1;
       points[i].vertex.z = init_pos.z-(rand()/(float)RAND_MAX)*0.1;
       points[i].vertex.c=color+i;
       points[i].velocity=0.6f;
       points[i].direction={0,0,-1};
       DLOG("Vertex %f %f %f",points[i].vertex.x,points[i].vertex.y,points[i].vertex.z);
    }
}

Effects::~Effects()
{

}
int Effects::init()
{
    return 1;
}
int Effects::simulate(float dt)
{
    for(int i=0;i<no_of_points;i++) {
       points[i].vertex.x += 10*points[i].velocity*(rand()/(float)RAND_MAX*2.0f-1.0f)*0.1;
       points[i].vertex.y += 10*points[i].velocity*(rand()/(float)RAND_MAX*2.0f-1.0f)*0.1;
       points[i].vertex.z += -10*points[i].velocity*(rand()/(float)RAND_MAX)*0.1;
       //points[i].vertex.c=color;
    }
    return 1;
}
int Effects::draw(BITMAP *bmp,MATRIX_f *matrix,int width)
{
    float xout,yout,zout;
    float x,y;
    for(int i=0;i<no_of_points;i++) {

       //void apply_matrix_f(const MATRIX_f *m, float x, y, z, *xout, *yout, *zout);
       //1. local ->world->camera
       apply_matrix_f(matrix,points[i].vertex.x,points[i].vertex.y,points[i].vertex.z,&xout,&yout,&zout);

       //void persp_project_f(float x, float y, float z, float *xout, float *yout);
       //2. camera->screen
       persp_project_f(xout,yout,zout,&x,&y);

       //draw quad in screen coordinates
       V3D_f left;
       left.x=x-width/2;
       left.y=y-width/2;
       left.z=zout;
       left.c=points[i].vertex.c;
       V3D_f top;
       top.x=x+width/2;
       top.y=y-width/2;
       top.z=zout;
       top.c=points[i].vertex.c;
       V3D_f right;
       right.x=x+width/2;
       right.y=y+width/2;
       right.z=zout;
       right.c=points[i].vertex.c;
       V3D_f bottom;
       bottom.x=x-width/2;
       bottom.y=y+width/2;
       bottom.z=zout;
       bottom.c=points[i].vertex.c;

       //void quad3d(BITMAP *bmp, int type, BITMAP *tex, V3D *v1, *v2, *v3, *v4);
       //3. rasterization
       quad3d_f(bmp,POLYTYPE_GCOL | POLYTYPE_ZBUF,NULL,&left,&top,&right,&bottom);
    }

    return 1;
}

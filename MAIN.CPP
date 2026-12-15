#include<stdio.h>
#include<conio.h>
#include<time.h>
#include<string>
#include<allegro.h>
#include"engine.h"
#include"aimport.h"
#include"effects.h"
#include"debug.h"

unsigned _stklen=0.5*1024*1024;
const int BLACKCOLOR=0;   //palette index for black color
const int WHITECOLOR=223;

int main()
{
    printf("Engine start...");
    dbg.open();
    Engine eng;
    eng.Init();

    AssetImporter asset;
    if(asset.load("kestrel.obj")==0) {
        printf("Error loading asset %s\n",asset.error());
        return 1;
    }

    MATRIX_f model, cam, final;
    float pos_x=0;float pos_y=0;float pos_z=0;
    float angle_x=0;float angle_y=0;float angle_z=5;
    AssetImporter::OBJVec3 *cv=(AssetImporter::OBJVec3*)std::malloc(asset.get()->nverts*sizeof(AssetImporter::OBJVec3));

    struct Nozzle { float x, y, z; int count; }; //count = max particles alive for this nozzle
    const Nozzle NOZZLES[] = {
        {  0.0f,  0.00f, -3.05f, 300 },     // main z+0.05
        { -1.0f, -0.12f, -3.25f, 150 },     // left pod z+0.05
        {  1.0f, -0.12f, -3.2f, 150 },      // right pod z+0.05
    };


    Effects main_pod(NOZZLES[0].count,NOZZLES[0].x,NOZZLES[0].y,NOZZLES[0].z,160);   // 160 = start of fire ramp
    Effects left_pod(NOZZLES[1].count,NOZZLES[1].x,NOZZLES[1].y,NOZZLES[1].z,160);
    Effects right_pod(NOZZLES[2].count,NOZZLES[2].x,NOZZLES[2].y,NOZZLES[2].z,160);

    PALETTE  pal;
    BITMAP *tex = load_pcx("kestrel.pcx", pal);       // texture + itspalette
    if (!tex) { allegro_message("can't load kestrel.pcx"); return 1; }
    set_palette(pal);                                  // 8-bit mod: use the texture's colours

    // 6. fill stars
    int k=0;
    int stars_x[300];
    int stars_y[300];
    srand(time(0));
    while(k<300)
    {
       stars_x[k]=rand() % SCREEN_W;
       stars_y[k]=rand() % SCREEN_H;
       k++;
    }


    BITMAP  *buffer = create_bitmap(SCREEN_W, SCREEN_H);   // back buffer
    ZBUFFER *zbuf   = create_zbuffer(buffer);
    set_zbuffer(zbuf);
    main_pod.zbuffer = left_pod.zbuffer = right_pod.zbuffer = zbuf;   // hide flame behind the ship
    set_projection_viewport(0, 0, SCREEN_W, SCREEN_H);     // maps camera space to pixels

    long long m_ticks_init=uclock();
    long long m_ticks_start=m_ticks_init; //for frame time dt
    long long m_ticks_elapsed;
    float m_fps=0;
    float dt=0;
    unsigned  int m_frame_no=0;
    bool m_exit=false; //var for debugger exit
	for(;;) {
      m_frame_no++;
      m_ticks_elapsed=uclock();
      dt=(m_ticks_elapsed-m_ticks_start)/(float)UCLOCKS_PER_SEC;
      m_ticks_start=m_ticks_elapsed;
      if(m_ticks_elapsed-m_ticks_init>UCLOCKS_PER_SEC)
      {
         m_fps=m_frame_no;
         m_frame_no=0;
         m_ticks_init=m_ticks_elapsed;
      }


     /* Allegro coord system in 3D - right hand side

              |+y
              |      /+z
              |    /
              |  /
              |/
     <-------------------
     +x     / |         -x
          /   |
        /     |
      / -z    |
              |-y
     */
     if (keypressed()) {
        int k = readkey();
        int ascii=k & 0xFF;
        int scan =k >>8;
        if (scan == KEY_ESC) break;        // scan code part, for arrows and F-keys
        if (scan == KEY_LEFT)
            pos_x+=15*dt;
        if (scan == KEY_RIGHT)
            pos_x-=15*dt;
        if (scan == KEY_UP)
            pos_y+=15*dt;
        if (scan == KEY_DOWN)
            pos_y-=15*dt;
        if (ascii == 'a')
            pos_z+=15*dt;
        if (ascii == 'z')
            pos_z-=15*dt;
        if (ascii == 'q')
            angle_x+=15*dt;
        if (ascii == 'w')
            angle_y+=15*dt;
        if (ascii == 'e')
            angle_z+=15*dt;
        if (ascii == 'r')
            angle_x=angle_y=angle_z=0;

     }

     /* camera: at (0,0,-10), looking toward the origin */
     get_camera_matrix_f(&cam, 0, 0, -10,   0, 0, 1,   0, 1, 0,   32, 1.0);

     /* object: scale 1, rotated by ship_angle around x/y/z , placed at ship_x/y/z */
     get_transformation_matrix_f(&model, 1.0, angle_x, angle_y, angle_z, pos_x, pos_y, pos_z);

     /* model  world  camera, in one matrix */
     matrix_mul_f(&model, &cam, &final);

     for (int i = 0; i < asset.get()->nverts; i++)
        apply_matrix_f(&final, asset.get()->verts[i].x, asset.get()->verts[i].y, asset.get()->verts[i].z, &cv[i].x, &cv[i].y, &cv[i].z);

     clear_to_color(buffer, BLACKCOLOR);
     clear_zbuffer(zbuf, 0);

     //update simulation
     main_pod.simulate(dt);
     left_pod.simulate(dt);
     right_pod.simulate(dt);

     //draw stars
     for (int i=0;i<k;i++)
       textout_ex(buffer, ::font,(const char *)"+", stars_x[i],stars_y[i],WHITECOLOR, -1);

     for (int i = 0; i < asset.get()->nfaces; i++) {
        const AssetImporter::OBJFace &f = asset.get()->faces[i];

        // 1. backface culling (camera space; camera at 0,0,0 looking down +z)
        const AssetImporter::OBJVec3 &a = cv[f.v[0]], &b = cv[f.v[1]], &c = cv[f.v[2]];
        float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
        float vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
        float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
        if (nx * a.x + ny * a.y + nz * a.z >= -1e-4f)  // facing away  skip
          continue;                                    // (if the model vanishes, use <= 0)

        // 2. build the polygon: camera-space position + texture coordinates
        V3D_f vin[OBJ_MAXFV], vout_s[64], vtmp_s[64];
        V3D_f *pin[OBJ_MAXFV], *pout[64],*ptmp[64];
        int flags[64];
        for (int k = 0; k < 64; k++) { pout[k] = &vout_s[k]; ptmp[k] = &vtmp_s[k]; }

        for (int k = 0; k < f.n; k++) {
            const AssetImporter::OBJVec3 &p = cv[f.v[k]];
            vin[k].x = p.x;  vin[k].y = p.y;  vin[k].z = p.z;
            vin[k].u = vin[k].v = 0;
            if (f.t[k] >= 0) {
                vin[k].u = asset.get()->tex[f.t[k]].u * tex->w;              // OBJ 0..1  texels
                vin[k].v = (1.0f - asset.get()->tex[f.t[k]].v) * tex->h;     // OBJ v points up
            }
            vin[k].c = 0;
            pin[k] = &vin[k];
        }

        // 3. clip against the near plane and screen edges
        int n = clip3d_f(POLYTYPE_PTEX, 0.1f, 0, f.n, (AL_CONST V3D_f **)pin, pout, ptmp, flags);    if (n < 3) continue;

        // 4. perspective projection  screen pixels (z is kept for the z-buffer)
        for (int k = 0; k < n; k++)
            persp_project_f(pout[k]->x, pout[k]->y, pout[k]->z, &pout[k]->x, &pout[k]->y);

        // 5. fill the polygon
        polygon3d_f(buffer,POLYTYPE_PTEX | POLYTYPE_ZBUF, tex, n, pout);
     }

     main_pod.draw(buffer,&final,6);
     left_pod.draw(buffer,&final,6);
     right_pod.draw(buffer,&final,6);

     textout_ex(buffer,
                ::font,
                (const char *)("FPS: "+ std::to_string(m_fps).substr(0,std::to_string(m_fps).find('.'))+" "+std::to_string(dt)).c_str(),
                20, 20,WHITECOLOR, -1);

     // 7. show the finished frame

     vsync();
     blit(buffer, screen, 0, 0, 0, 0, SCREEN_W, SCREEN_H);

     eng.Run();

     if(m_exit)
        break;
     }

     destroy_zbuffer(zbuf);
     destroy_bitmap(buffer);
     destroy_bitmap(tex);
     std::free(cv);

     return 0;
}
END_OF_MAIN()

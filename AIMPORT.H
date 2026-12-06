#ifndef AIMPORT_H
#define AIMPORT_H

#define OBJ_MAXFV 8          /* max vertices per stored face */

class AssetImporter{
    public:
        AssetImporter();
        ~AssetImporter();
        AssetImporter(const AssetImporter &) = delete;      /* owns malloc'd memory */
        AssetImporter &operator=(const AssetImporter &) = delete;

        typedef struct { float x, y, z; } OBJVec3;
        typedef struct { float u, v;    } OBJVec2;

        typedef struct {
            int n;                   /* vertex count (3..OBJ_MAXFV) */
            int v[OBJ_MAXFV];        /* position index (0-based) */
            int t[OBJ_MAXFV];        /* texcoord index, -1 if none */
            int nm[OBJ_MAXFV];       /* normal index,   -1 if none */
            int mat;                 /* material index, -1 if none */
        } OBJFace;

        typedef struct {
            char  name[64];
            float kd[3];             /* diffuse color 0..1 */
            char  map_kd[256];       /* texture path (resolved relative to the .mtl), "" if none */
            void *user;              /* free for the app (e.g. BITMAP *) */
        } OBJMaterial;

        typedef struct {
            OBJVec3     *verts;   int nverts;
            OBJVec2     *tex;     int ntex;
            OBJVec3     *norms;   int nnorms;
            OBJFace     *faces;   int nfaces;
            OBJMaterial *mats;    int nmats;
        } OBJModel;

        /* returns 1 on success, 0 on failure */
        int  load(const char *filename);
        void unload();
        int triangulate();
        const char *error() const { return error_msg;}
        OBJModel *get() { return &model;}
    private:
        int load_mtl(const char *filename, int *matcap);
        int find_mat(const char *name) const;
        OBJModel model;
        char error_msg[256];
};
#endif

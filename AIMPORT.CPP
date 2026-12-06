#include"aimport.h"
#include<cctype>
#include<cstdio>
#include<cstdlib>
#include<cstring>
#include<allegro.h>

namespace {
    /* make sure array *p (capacity *cap) can hold 'need' elements */
    template <class T>
    static bool grow(T **p, int *cap, int need)
    {
        if (need <= *cap) return true;
        int nc = *cap ? *cap * 2 : 64;
        while (nc < need) nc *= 2;
        T *np = (T *)std::realloc(*p, nc * sizeof(T));
        if (!np) return false;
        *p = np;
        *cap = nc;
        return true;
    }
    
    static char *skip_ws(char *s)
    {
        while (*s == ' ' || *s == '\t') s++;
        return s;
    }
    
    static void rtrim(char *s)
    {
        int n = (int)std::strlen(s);
        while (n > 0 && std::isspace((unsigned char)s[n - 1])) s[--n] = 0;
    }
    
    /* "dir/file.obj" ->  "dir/" */
    static void dir_of(const char *path, char *out, int size)
    {
        const char *a= std::strrchr(path, '/');
        const char *b = std::strrchr(path, '\\');
        const char *s = (a > b) ? a : b;
        int n = s ? (int)(s - path) + 1 : 0;
        if (n >= size) n = size - 1;
        std::memcpy(out, path, n);
        out[n] = 0;
    }
    
    static void join_path(const char *dir, const char *name, char *out, int size)
    {
        if (name[0] == '/' || name[0] == '\\' || (name[0] && name[1] == ':'))
            dir = "";                                /* absolute path */
        std::snprintf(out, size, "%s%s", dir, name);
    }
     /* keword match: "mtllib xyz" matches "mtllib" (must be followed by space)*/
    static bool is_cmd(const char *p, const char *cmd)
    {
        size_t n = std::strlen(cmd);
        return std::strncmp(p, cmd, n) == 0 && std::isspace((unsigned char)p[n]);
    }
    
    /* OBJ index -> 0-based (handles negative/relative indices) */
    static int fix_index(long i, int count)
    {
        if (i > 0) return (int)i - 1;
        if (i < 0) return count + (int)i;
        return -1;
    }
    
    static bool is_num_start(char c)
    {
        return c == '-' || std::isdigit((unsigned char)c);
    }
    
    /* parse one face corner "v", "v/t", "v//n", "v/t/n"; returns NULL if no index */
    static char *parse_fv(char *s, int nv, int nt, int nn, int *v, int *t, int *n)
    {
        char *e;
        *v = *t = *n = -1;
    
        *v = fix_index(std::strtol(s, &e, 10), nv);
        if (e == s) return NULL;
        s = e;
        if (*s == '/') {
            s++;
            if (is_num_start(*s)) {
                *t = fix_index(std::strtol(s, &e, 10), nt);
                s = e;
           }
            if (*s == '/') {
                s++;
                if(is_num_start(*s)) {
                    *n = fix_index(std::strtol(s, &e, 10), nn);
                   s = e;
                }
            }
        }
        return s;
    }
    
}

AssetImporter::AssetImporter()
{
    std::memset(&model, 0, sizeof(model));   /* all pointes NULL, all counts 0 */
    error_msg[0] = '\0';
}

AssetImporter::~AssetImporter()
{
    unload();
}

void AssetImporter::unload()
{

    /* textures first: they live insid mats[], which is freed below */
    for (int i = 0; i <  model.nmats; i++) {
        if (model.mats[i].user) {
            destroy_bitmap((BITMAP *)model.mats[i].user);
            model.mats[i].user = NULL;
        }
    }
    std::free(model.verts);     /* free(NULL) is safe, so this works */
    std::free(model.tex);       /* even if nothing was loaded        */
    std::free(model.norms);
    std::free(model.faces);
    std::free(model.mats);
    std::memset(&model, 0, sizeof model);
}

/* returns 1 ok, 0 file missing (not fatal), -1 out of memory */
int AssetImporter::load_mtl(const char *filename, int *matcap)
{
    FILE *f = std::fopen(filename, "r");
    char line[512], dir[256];
    OBJMaterial *cur = NULL;

    if (!f) return 0;
    dir_of(filename, dir, sizeof dir);

    while (std::fgets(line, sizeof line, f)) {
        rtrim(line);
        char *p = skip_ws(line);

        if (is_cmd(p, "newmtl")) {
            if (!grow(&model.mats, matcap, model.nmats + 1)) {
                std::fclose(f);
                return -1;
            }
            cur = &model.mats[model.nmats++];
            std::memset(cur, 0, sizeof *cur);
            std::strncpy(cur->name, skip_ws(p + 6), sizeof cur->name - 1);
            cur->kd[0] = cur->kd[1] = cur->kd[2] = 0.8f;
        }
        else if (cur && is_cmd(p, "Kd")) {
            std::sscanf(p + 2, "%f %f %f", &cur->kd[0], &cur->kd[1], &cur->kd[2]);
        }
        else if (cur && is_cmd(p, "map_Kd")) {
            /* options like "-s 1 1 1" may come first: file name is the last token */
            char *name = std::strrchr(p, ' ');
            char *tab  = std::strrchr(p, '\t');
            if (tab > name) name = tab;
            name = name ? name + 1 : p + 6;
            join_path(dir, name, cur->map_kd, sizeof cur->map_kd);
        }
    }
    std::fclose(f);
    return 1;
}

int AssetImporter::find_mat(const char *name) const
{
    for (int i = 0; i < model.nmats; i++)
        if (std::strcmp(model.mats[i].name, name) == 0)
            return i;
    return -1;
}


int AssetImporter::load(const char *filename)
{
    FILE *f;
    char line[1024], dir[256];
    int vcap = 0, tcap = 0, ncap = 0, fcap = 0, mcap = 0;
    int curmat = -1, lineno = 0;

    unload();                      /* reloading frees the previous model*/
    error_msg[0] = '\0';

    f = std::fopen(filename, "r");
    if (!f) {
        std::snprintf(error_msg, sizeof(error_msg), "can't open %s", filename);
        return 0;
    }
    dir_of(filename, dir, sizeof dir);

    while (std::fgets(line, sizeof line, f)) {
        lineno++;
        rtrim(line);
        char *p = skip_ws(line);

        if (is_cmd(p, "v")) {
            if (!grow(&model.verts, &vcap, model.nverts + 1)) goto nomem;
            OBJVec3 *v = &model.verts[model.nverts++];
            v->x = v->y = v->z = 0;
            std::sscanf(p + 1, "%f %f %f", &v->x, &v->y, &v->z);
        }
        else if (is_cmd(p, "vt")) {
            if (!grow(&model.tex, &tcap, model.ntex + 1)) goto nomem;
            OBJVec2 *t = &model.tex[model.ntex++];
            t->u = t->v = 0;
           std::sscanf(p + 2, "%f %f", &t->u, &t->v);
        }
        else if (is_cmd(p, "vn")) {
            if (!grow(&model.norms, &ncap, model.nnorms + 1)) goto nomem;
            OBJVec3 *n = &model.norms[model.nnorms++];
            n->x = n->y = n->z = 0;
            std::sscanf(p + 2, "%f %f %f", &n->x, &n->y, &n->z);
        }
        else if (is_cmd(p, "f")) {
            int cv[64], ct[64], cn[64], cnt = 0;
            char *s = p + 1;

            /* read all corners */
            for (;;) {
               s = skip_ws(s);
                if (!*s || cnt >= 64) break;
                s = parse_fv(s, model.nverts, model.ntex, model.nnorms,
                            &cv[cnt], &ct[cnt], &cn[cnt]);
                if (!s) break;
                if (cv[cnt] < 0 || cv[cnt] >= model.nverts) {
                    std::snprintf(error_msg, sizeof(error_msg),
                                  "%s line %d: bad vertex index", filename, lineno);
                    goto fail;
                }
                if (ct[cnt] >= model.ntex)   ct[cnt] = -1;
                if (cn[cnt] >= model.nnorms) cn[cnt] = -1;
                cnt++;
                while (*s && !std::isspace((unsigned char)*s)) s++;   /* skip junk */
            }
            if (cnt < 3) continue;

            /* store as one face, or fan-split big polygons into triangles */
            int first = 1, last = (cnt <= OBJ_MAXFV) ? 1 : cnt -2;
            for (int i = first; i <= last; i++) {
                if (!grow(&model.faces, &fcap, model.nfaces + 1)) goto nomem;
                OBJFace *fc = &model.faces[model.nfaces++];
                fc->mat = curmat;
                if (cnt <= OBJ_MAXFV) {
                    fc->n = cnt;
                    for (int j = 0; j < cnt; j++) {
                        fc->v[j] = cv[j]; fc->t[j] = ct[j]; fc->nm[j] = cn[j];
                    }
                } else {
                    int k[3] = { 0, i, i + 1 };
                    fc->n = 3;
                    for (int j = 0; j < 3; j++) {
                        fc->v[j] = cv[k[j]]; fc->t[j] = ct[k[j]]; fc->nm[j] = cn[k[j]];
                    }
                }
            }
        }
        else if (is_cmd(p, "mtllib")) {
            char path[512];
            join_path(dir, skip_ws(p + 6), path, sizeof path);
            if (load_mtl(path, &mcap) < 0) goto nomem;
        }
        else if (is_cmd(p, "usemtl")) {
            curmat = find_mat(skip_ws(p + 6));
        }
        /* '#', o, g, s, l, p and anything else: ignored */
    }

    std::fclose(f);
    if (model.nverts == 0 || model.nfaces == 0) {
        std::snprintf(error_msg, sizeof(error_msg), "%s: no geometry", filename);
        unload();
        return 0;
    }
    return 1;

nomem:
    std::strcpy(error_msg, "out of memory");
fail:
    std::fclose(f);
    unload();
    return 0;
}
//returns 1 OK, 0 error
int AssetImporter::triangulate()
{

    int total = 0;
    for (int i = 0; i < model.nfaces; i++)
       total += model.faces[i].n - 2;             /* n corners -> n-2 triangles */

    if (total == model.nfaces) return 1;          /* already all triangles */

    OBJFace *tris = (OBJFace *)std::malloc(total *sizeof(OBJFace));
    if (!tris) {

        std::strcpy(error_msg, "out of memory");
        return 0;
    }

    int k = 0;
    for (int i = 0; i < model.nfaces; i++) {
        const OBJFace &f = model.faces[i];
        for (int j = 1; j < f.n - 1; j++) {
            OBJFace &t = tris[k++];
            int idx[3] = { 0, j, j + 1 };
            t.n = 3;
            t.mat = f.mat;
            for (int c = 0; c < 3; c++) {
                t.v[c]   = f.v[idx[c]];
                t.t[c]  = f.t[idx[c]];
                t.nm[c] = f.nm[idx[c]];
            }
        }
    }

    std::free(model.faces);
    model.faces  = tris;
    model.nfaces = total;
    return 1;
}

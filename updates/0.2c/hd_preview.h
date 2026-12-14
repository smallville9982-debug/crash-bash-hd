/* Independent opt-in static HD geometry preview. Included by gfx.c. */
#include "cgltf.h"

typedef struct { float p[3]; } HDPoint;
typedef struct { HDPoint p[3]; unsigned color; } HDFace;
static HDFace *hd_faces;
static size_t hd_count;
static int hd_attempted;
static float hd_center[3], hd_extent;

static unsigned hd_color(const cgltf_node *n) {
    const char *s = n->name ? n->name : "";
    if (strstr(s,"Shorts") || strcmp(s,"Cloth")==0) return 0xD08032u;
    if (strstr(s,"Shoes")) return 0x3030C0u;
    if (strstr(s,"Pupil")) return 0x181818u;
    if (strstr(s,"Eyes")) return 0xF5F5F5u;
    if (strstr(s,"Skin")) return 0x70C6F0u;
    return 0x207BEAu;
}
static int hd_load_preview(const char *path) {
    cgltf_options opt = {0}; cgltf_data *d = NULL;
    size_t i,j,k,c=0; int ok=0;
    float lo[3]={INFINITY,INFINITY,INFINITY}, hi[3]={-INFINITY,-INFINITY,-INFINITY};
    if(cgltf_parse_file(&opt,path,&d)!=cgltf_result_success ||
       cgltf_load_buffers(&opt,d,path)!=cgltf_result_success || cgltf_validate(d)!=cgltf_result_success) goto done;
    for(i=0;i<d->nodes_count;i++) if(d->nodes[i].mesh) {
        const cgltf_mesh *m=d->nodes[i].mesh;
        for(j=0;j<m->primitives_count;j++) {
            const cgltf_primitive *p=&m->primitives[j]; const cgltf_accessor *a=NULL;
            if(p->type!=cgltf_primitive_type_triangles || p->has_draco_mesh_compression) goto done;
            for(k=0;k<p->attributes_count;k++) if(p->attributes[k].type==cgltf_attribute_type_position) a=p->attributes[k].data;
            if(!a || a->type!=cgltf_type_vec3) goto done;
            size_t ni=p->indices?p->indices->count:a->count;
            if(ni%3 || ni/3>200000-c) goto done;
            c+=ni/3;
        }
    }
    if(!c || !(hd_faces=calloc(c,sizeof(*hd_faces)))) goto done;
    for(i=0;i<d->nodes_count;i++) if(d->nodes[i].mesh) {
        const cgltf_node *n=&d->nodes[i]; float mat[16]; cgltf_node_transform_world(n,mat);
        for(j=0;j<n->mesh->primitives_count;j++) {
            const cgltf_primitive *p=&n->mesh->primitives[j]; const cgltf_accessor *a=NULL;
            for(k=0;k<p->attributes_count;k++) if(p->attributes[k].type==cgltf_attribute_type_position) a=p->attributes[k].data;
            size_t ni=p->indices?p->indices->count:a->count;
            for(k=0;k<ni;k+=3) {
                HDFace *f=&hd_faces[hd_count++]; f->color=hd_color(n);
                for(int v=0;v<3;v++) {
                    size_t ix=p->indices?cgltf_accessor_read_index(p->indices,k+v):k+v; float q[3];
                    if(ix>=a->count || !cgltf_accessor_read_float(a,ix,q,3)) goto done;
                    for(int t=0;t<3;t++) {
                        float z=mat[t]*q[0]+mat[4+t]*q[1]+mat[8+t]*q[2]+mat[12+t];
                        if(!isfinite(z)) goto done;
                        f->p[v].p[t]=z; if(z<lo[t])lo[t]=z; if(z>hi[t])hi[t]=z;
                    }
                }
            }
        }
    }
    for(int t=0;t<3;t++) { hd_center[t]=(lo[t]+hi[t])*0.5f; float e=hi[t]-lo[t]; if(e>hd_extent)hd_extent=e; }
    if(!isfinite(hd_extent) || hd_extent<=0) goto done;
    ok=1;
done:
    if(d)cgltf_free(d);
    if(!ok){free(hd_faces);hd_faces=NULL;hd_count=0;}
    fprintf(stderr,"HD preview: %s (%zu triangles)\n",ok?"loaded":"failed",hd_count);
    return ok;
}
static void hd_preview_draw(void) {
    if(!hd_attempted) { const char *path=SDL_getenv("CRASHBASH_HD_PREVIEW"); hd_attempted=1; if(path && *path) hd_load_preview(path); }
    if(!hd_count || hd_count+2>(size_t)(MAX_TRIS-NumTris)) return;
    int clip=CurClip, depth=DepthOn, face=MarkFace; uint64_t object=MarkObject,owner=MarkOwner;
    gfx_use_clip(0); gfx_set_depth(0); gfx_mark(0,0); gfx_mark_owner(0);
    float size=ScreenH*0.42f, cx=ScreenW*0.77f, cy=ScreenH*0.50f;
    float angle=(float)(SDL_GetTicks()%16000)*6.2831853f/16000.0f, co=cosf(angle),si=sinf(angle);
    GfxVert bg[4]={{cx-size*.55f,cy-size*.55f,1,0,0,0xff292322u},{cx+size*.55f,cy-size*.55f,1,0,0,0xff292322u},{cx-size*.55f,cy+size*.55f,1,0,0,0xff292322u},{cx+size*.55f,cy+size*.55f,1,0,0,0xff292322u}};
    gfx_quad(-10,bg,NULL,GFX_OPAQUE);
    for(size_t i=0;i<hd_count;i++) {
        HDFace *f=&hd_faces[i]; GfxVert v[3]; float q[3][3], z=0;
        for(int j=0;j<3;j++) {
            float x=(f->p[j].p[0]-hd_center[0])/hd_extent,y=(f->p[j].p[1]-hd_center[1])/hd_extent,d=(f->p[j].p[2]-hd_center[2])/hd_extent;
            q[j][0]=co*x+si*d; q[j][1]=y; q[j][2]=-si*x+co*d; z+=q[j][2]/3;
            v[j]=(GfxVert){cx+q[j][0]*size,cy-y*size,1,0,0,0};
        }
        float ax=q[1][0]-q[0][0],ay=q[1][1]-q[0][1],az=q[1][2]-q[0][2],bx=q[2][0]-q[0][0],by=q[2][1]-q[0][1],bz=q[2][2]-q[0][2];
        float nx=ay*bz-az*by,ny=az*bx-ax*bz,nz=ax*by-ay*bx,l=sqrtf(nx*nx+ny*ny+nz*nz);
        float shade=l>0?0.35f+0.65f*fabsf((ny*.6f+nz*.8f)/l):0.5f;
        unsigned color=0xff000000u; for(int t=0;t<3;t++)color|=(unsigned)(((f->color>>(8*t))&255)*shade)<<(8*t);
        for(int j=0;j<3;j++)v[j].rgba=color;
        gfx_tri(-500-(int)(z*400),v,NULL,GFX_OPAQUE);
    }
    gfx_use_clip(clip);gfx_set_depth(depth);gfx_mark(object,face);gfx_mark_owner(owner);
}

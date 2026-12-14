/* Independent opt-in static HD geometry preview. Included by gfx.c. */
#include "cgltf.h"

typedef struct { float p[3], uv[2]; } HDPoint;
typedef struct { HDPoint p[3]; unsigned color; int image; } HDFace;
static HDFace *hd_faces;
static size_t hd_count;
static int hd_attempted;
/* Keep original PNG resolution. Repeat horizontally where the supplied UVs exceed 1. */
#define HD_IMAGES 16
static struct { uint32_t *pixels; int w,h,base_w; } hd_images[HD_IMAGES];
static size_t hd_image_count;
static int hd_read_image(const cgltf_image *img, size_t index, int repeat) {
    const cgltf_buffer_view *bv=img->buffer_view;
    if (!bv || !bv->buffer || !bv->buffer->data || !bv->size) return 0;
    SDL_IOStream *io=SDL_IOFromConstMem((const uint8_t *)bv->buffer->data+bv->offset,bv->size);
    SDL_Surface *s=io?SDL_LoadPNG_IO(io,true):NULL;
    if (!s) return 0;
    SDL_Surface *rgba=SDL_ConvertSurface(s,SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(s);
    if (!rgba) return 0;
    int w=rgba->w,h=rgba->h;
    if (w<=0 || h<=0 || w>4096/repeat || h>4096) { SDL_DestroySurface(rgba); return 0; }
    uint32_t *pixels=malloc((size_t)w*repeat*h*4);
    if (!pixels) { SDL_DestroySurface(rgba); return 0; }
    for (int y=0;y<h;y++) for (int r=0;r<repeat;r++)
        memcpy(pixels+(size_t)y*w*repeat+r*w,(const uint8_t *)rgba->pixels+(size_t)y*rgba->pitch,(size_t)w*4);
    SDL_DestroySurface(rgba);
    hd_images[index].pixels=pixels; hd_images[index].w=w*repeat; hd_images[index].h=h; hd_images[index].base_w=w;
    fprintf(stderr,"HD texture %zu: %dx%d (repeat %d)\n",index,w,h,repeat);
    return 1;
}
/* Never reset the shared atlas while the game's queued triangles refer to it. */
static const GfxTex *hd_art(size_t i) {
    uint64_t id=0x4844505245560000ULL+(uint64_t)i+1;
    IdSlot *slot=&IdCache[(id*0x9E3779B97F4A7C15ULL)>>48];
    int w=hd_images[i].w,h=hd_images[i].h,x=ShelfX,y=ShelfY;
    if (!hd_images[i].pixels) return NULL;
    if (!(slot->gen==IdGen && slot->id==id)) {
        if (w+2>AtlasSize || h+2>AtlasSize || NumTextures>=MAX_TEXTURES) return NULL;
        if (x+w+2>AtlasSize) y+=ShelfH;
        if (y+h+2>AtlasSize) return NULL;
    }
    return gfx_texture_art(id,hd_images[i].pixels,w,h,w,h);
}
static float hd_center[3], hd_extent, hd_height, hd_bottom;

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
    fprintf(stderr,"CRASHBASH_HD_02F_CHARACTER\n");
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
    if (d->images_count>HD_IMAGES) goto done;
    hd_image_count=d->images_count;
    int repeats[HD_IMAGES]={0};
    for (i=0;i<hd_image_count;i++) repeats[i]=1;
    for(i=0;i<d->nodes_count;i++) if(d->nodes[i].mesh) {
        const cgltf_node *n=&d->nodes[i]; float mat[16]; cgltf_node_transform_world(n,mat);
        for(j=0;j<n->mesh->primitives_count;j++) {
            const cgltf_primitive *p=&n->mesh->primitives[j]; const cgltf_accessor *a=NULL,*uv=NULL;
            int image=-1;
            for(k=0;k<p->attributes_count;k++) {
                if(p->attributes[k].type==cgltf_attribute_type_position) a=p->attributes[k].data;
                if(p->attributes[k].type==cgltf_attribute_type_texcoord && p->attributes[k].index==0) uv=p->attributes[k].data;
            }
            if (p->material && p->material->has_pbr_metallic_roughness && uv && uv->count==a->count) {
                const cgltf_texture_view *tv=&p->material->pbr_metallic_roughness.base_color_texture;
                if (tv->texture && tv->texture->image && tv->texcoord==0)
                    image=(int)(tv->texture->image-d->images);
            }
            if (image<0 || (size_t)image>=hd_image_count) image=-1;
            size_t ni=p->indices?p->indices->count:a->count;
            for(k=0;k<ni;k+=3) {
                HDFace *f=&hd_faces[hd_count++]; f->color=hd_color(n); f->image=image;
                for(int v=0;v<3;v++) {
                    size_t ix=p->indices?cgltf_accessor_read_index(p->indices,k+v):k+v; float q[3];
                    if(ix>=a->count || !cgltf_accessor_read_float(a,ix,q,3)) goto done;
                    if (image>=0) {
                        float *t=f->p[v].uv;
                        if (!cgltf_accessor_read_float(uv,ix,t,2) || !isfinite(t[0]) || !isfinite(t[1]) || t[0]<0 || t[0]>2 || t[1]<0 || t[1]>1) goto done;
                        if(t[0]>1) repeats[image]=2;
                    }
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
    hd_height=hi[1]-lo[1]; hd_bottom=lo[1];
    if(!isfinite(hd_extent) || hd_extent<=0 || !isfinite(hd_height) || hd_height<=0) goto done;
    for(i=0;i<hd_image_count;i++) if(!hd_read_image(&d->images[i],i,repeats[i])) goto done;
    ok=1;
done:
    if(d)cgltf_free(d);
    if(!ok){free(hd_faces);hd_faces=NULL;hd_count=0; for(i=0;i<hd_image_count;i++){free(hd_images[i].pixels);hd_images[i].pixels=NULL;}}
    fprintf(stderr,"HD preview: %s (%zu triangles)\n",ok?"loaded":"failed",hd_count);
    return ok;
}
static void hd_preview_draw(void) {
    const char *character=SDL_getenv("CRASHBASH_HD_CHARACTER");
    if(character && *character) return;
    if(!hd_attempted) { const char *path=SDL_getenv("CRASHBASH_HD_PREVIEW"); hd_attempted=1; if(path && *path) hd_load_preview(path); }
    if(!hd_count || hd_count+2>(size_t)(MAX_TRIS-NumTris)) return;
    const GfxTex *tex[HD_IMAGES]={0};
    static int warned=0;
    for(size_t i=0;i<hd_image_count;i++) {
        tex[i]=hd_art(i);
        if(!tex[i] && !warned) { fprintf(stderr,"HD preview: atlas full; using fallback color\n"); warned=1; }
    }
    int clip=CurClip, depth=DepthOn, face=MarkFace; uint64_t object=MarkObject,owner=MarkOwner;
    gfx_use_clip(0); gfx_set_depth(0); gfx_mark(0,0); gfx_mark_owner(0);
    float size=ScreenH*0.42f, cx=ScreenW*0.77f, cy=ScreenH*0.50f;
    float angle=(float)(SDL_GetTicks()%16000)*6.2831853f/16000.0f, co=cosf(angle),si=sinf(angle);
    GfxVert bg[4]={{cx-size*.55f,cy-size*.55f,1,0,0,0xff292322u},{cx+size*.55f,cy-size*.55f,1,0,0,0xff292322u},{cx-size*.55f,cy+size*.55f,1,0,0,0xff292322u},{cx+size*.55f,cy+size*.55f,1,0,0,0xff292322u}};
    gfx_quad(-10,bg,NULL,GFX_OPAQUE);
    for(size_t i=0;i<hd_count;i++) {
        HDFace *f=&hd_faces[i]; const GfxTex *texture=f->image>=0?tex[f->image]:NULL; GfxVert v[3]; float q[3][3], z=0;
        for(int j=0;j<3;j++) {
            float x=(f->p[j].p[0]-hd_center[0])/hd_extent,y=(f->p[j].p[1]-hd_center[1])/hd_extent,d=(f->p[j].p[2]-hd_center[2])/hd_extent;
            q[j][0]=co*x+si*d; q[j][1]=y; q[j][2]=-si*x+co*d; z+=q[j][2]/3;
            v[j]=(GfxVert){cx+q[j][0]*size,cy-y*size,1,0,0,0};
        }
        float ax=q[1][0]-q[0][0],ay=q[1][1]-q[0][1],az=q[1][2]-q[0][2],bx=q[2][0]-q[0][0],by=q[2][1]-q[0][1],bz=q[2][2]-q[0][2];
        float nx=ay*bz-az*by,ny=az*bx-ax*bz,nz=ax*by-ay*bx,l=sqrtf(nx*nx+ny*ny+nz*nz);
        float shade=l>0?0.35f+0.65f*fabsf((ny*.6f+nz*.8f)/l):0.5f;
        unsigned color=0xff000000u; for(int t=0;t<3;t++)color|=(unsigned)(((f->color>>(8*t))&255)*shade)<<(8*t);
        for(int j=0;j<3;j++) {
            v[j].rgba=color;
            if(texture) {
                unsigned light=(unsigned)(128*(0.65f+0.35f*shade));
                v[j].rgba=0xff000000u|light|(light<<8)|(light<<16);
                v[j].u=f->p[j].uv[0]*hd_images[f->image].base_w-0.5f;
                v[j].v=f->p[j].uv[1]*hd_images[f->image].h-0.5f;
                if(v[j].u<0)v[j].u=0;
                if(v[j].v<0)v[j].v=0;
                if(v[j].u>texture->w-1)v[j].u=texture->w-1;
                if(v[j].v>texture->h-1)v[j].v=texture->h-1;
            }
        }
        gfx_tri(-500-(int)(z*400),v,texture,GFX_OPAQUE);
    }
    gfx_use_clip(clip);gfx_set_depth(depth);gfx_mark(object,face);gfx_mark_owner(owner);
}

/* Static in-world replacement, only called by the opt-in Crate Crush hook.
 * Uses the active game's view transform; no gameplay data is written. */
int gfx_hd_character(int layer, int otz_add, int ot_len) {
    const char *path=SDL_getenv("CRASHBASH_HD_CHARACTER");
    if(!path || !*path || !MarkOwner || layer<0 || layer>=4096 || ot_len<=0) return 0;
    if(!hd_attempted) { hd_attempted=1; hd_load_preview(path); }
    if(!hd_count || hd_count>(size_t)(MAX_TRIS-NumTris)) return 0;
    const GfxTex *tex[HD_IMAGES]={0};
    for(size_t i=0;i<hd_image_count;i++) {
        tex[i]=hd_art(i);
        if(!tex[i]) return 0; /* keep original model if atlas cannot accommodate HD textures */
    }
    /* Original standing Crash's head is around y=-380, feet near y=0.
       GLB is Y-up; the game's Y is down, and forward is -Z. */
    float height=600.0f;
    const char *h=SDL_getenv("CRASHBASH_HD_HEIGHT");
    if(h && *h) { float f=(float)atof(h); if(isfinite(f) && f>=100 && f<=1000) height=f; }
    float scale=height/hd_height;
    unsigned light=168;
    const char *brightness=SDL_getenv("CRASHBASH_HD_LIGHT");
    if(brightness && *brightness) { float f=(float)atof(brightness); if(isfinite(f) && f>=64 && f<=220) light=(unsigned)f; }
    unsigned tint=0xff000000u|light|(light<<8)|(light<<16);
    float yaw=0.0f;
    const char *a=SDL_getenv("CRASHBASH_HD_YAW");
    if(a && *a) { float f=(float)atof(a); if(isfinite(f) && fabsf(f)<=360) yaw=f*0.01745329252f; }
    float co=cosf(yaw),si=sinf(yaw);
    int start=NumTris,olddepth=DepthOn,oldface=MarkFace;
    uint64_t oldobject=MarkObject;
    gfx_set_depth(1+layer*GFX_DEPTH_LAYERS/4096);
    gfx_mark(MarkOwner ^ 0x4844435241534801ULL,0);
    for(size_t i=0;i<hd_count;i++) {
        const HDFace *f=&hd_faces[i];
        const GfxTex *t=f->image>=0?tex[f->image]:NULL;
        ViewPoint q[3]; GfxVert v[3];
        int valid=1;
        for(int j=0;j<3;j++) {
            float x=(f->p[j].p[0]-hd_center[0])*scale;
            float y=-(f->p[j].p[1]-hd_bottom)*scale;
            float z=-(f->p[j].p[2]-hd_center[2])*scale;
            float xx=co*x+si*z,zz=-si*x+co*z;
            if(!isfinite(xx)||!isfinite(y)||!isfinite(zz)||fabsf(xx)>32760||fabsf(y)>32760||fabsf(zz)>32760) {valid=0;break;}
            SVECTOR p={(short)lroundf(xx),(short)lroundf(y),(short)lroundf(zz),0};
            project_point(&p,&q[j]);
            if(q[j].w<=1 || !isfinite(q[j].x) || !isfinite(q[j].y)) {valid=0;break;}
            v[j]=(GfxVert){q[j].x,q[j].y,q[j].w,0,0,0xff000000u|f->color};
            if(t) {
                v[j].rgba=tint;
                v[j].u=fminf(t->w-1,fmaxf(0,f->p[j].uv[0]*hd_images[f->image].base_w-0.5f));
                v[j].v=fminf(t->h-1,fmaxf(0,f->p[j].uv[1]*hd_images[f->image].h-0.5f));
            }
        }
        if(!valid) { NumTris=start; break; }
        int order=((int)points_order(&q[0],&q[1],&q[2])+otz_add)>>1;
        if(order<0 || order>=ot_len || layer+order>=4096) continue;
        gfx_mark(MarkOwner ^ 0x4844435241534801ULL,(int)i);
        gfx_tri(layer+order,v,t,GFX_OPAQUE);
    }
    gfx_set_depth(olddepth); gfx_mark(oldobject,oldface);
    if(NumTris==start) return 0;
    static int reported=0;
    if(!reported) {
        fprintf(stderr,"HD character: in-world Crash submitted %d / %zu triangles (static pose), height %.0f, light %u\n",NumTris-start,hd_count,height,light);
        if(Window) SDL_SetWindowTitle(Window,"Crash Bash HD 0.2f");
        reported=1;
    }
    return 1;
}

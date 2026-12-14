/* HD geometry and opt-in CPU idle/run. Included by gfx.c. */
#include "cgltf.h"

typedef struct { float p[3], uv[2]; uint32_t skin_index; } HDPoint;
typedef struct { HDPoint p[3]; unsigned color; int image; } HDFace;
static HDFace *hd_faces;
static size_t hd_count;
static int hd_attempted;
/* CPU skinning prototype. The GLB contains the source's weighted joints,
 * and up to eight original influences per vertex. We animate selected joints
 * by rotating around their bind-world pivots and propagate those transforms
 * down the hierarchy. No game state is changed. */
#define HD_MAX_JOINTS 256
#define HD_MAX_SKIN_VERTICES 600000

typedef struct {
    float bind[3], posed[3], weights[8];
    uint16_t joints[8];
} HDVertex;
typedef struct {
    float pivot[3], delta[12]; /* row-major 3x4 affine transform */
    int parent, motion, state;
} HDJoint;
static HDVertex *hd_skin_vertices;
static size_t hd_skin_count, hd_skin_capacity, hd_joint_count;
static HDJoint hd_joints[HD_MAX_JOINTS];
static int hd_pose_ready;
static uint64_t hd_last_pose;

static int hd_init_skin(const cgltf_skin *skin) {
    if (!skin || !skin->joints_count || skin->joints_count>HD_MAX_JOINTS ||
        !skin->inverse_bind_matrices ||
        skin->inverse_bind_matrices->count!=skin->joints_count ||
        skin->inverse_bind_matrices->type!=cgltf_type_mat4) return 0;
    hd_joint_count=skin->joints_count;
    int motions=0;
    for (size_t i=0;i<hd_joint_count;i++) {
        HDJoint *joint=&hd_joints[i];
        const cgltf_node *n=skin->joints[i];
        if (!n) return 0;
        memset(joint,0,sizeof(*joint));
        joint->parent=-1;
        float m[16], ib[16];
        cgltf_node_transform_world(n,m);
        if (!cgltf_accessor_read_float(skin->inverse_bind_matrices,i,ib,16)) return 0;
        /* This prototype requires bind-world positions and inverse binds that
           cancel to identity (the supplied rig uses this convention). */
        for (int col=0;col<4;col++) for (int row=0;row<4;row++) {
            float v=0;
            for (int k=0;k<4;k++) v+=m[k*4+row]*ib[col*4+k];
            if (!isfinite(v) || fabsf(v-(row==col?1.0f:0.0f))>0.002f) return 0;
        }
        for (int k=0;k<3;k++) joint->pivot[k]=m[12+k];
        for (const cgltf_node *p=n->parent;p;p=p->parent) {
            for (size_t j=0;j<hd_joint_count;j++) if (skin->joints[j]==p) {
                joint->parent=(int)j;
                break;
            }
            if (joint->parent>=0) break;
        }
        if (n->name) {
            if (!strcmp(n->name,"Bone_L_UpperArm")) {joint->motion=1; motions|=1;}
            if (!strcmp(n->name,"Bone_R_UpperArm")) {joint->motion=2; motions|=2;}
            if (!strcmp(n->name,"Bone_Head")) {joint->motion=3; motions|=4;}
            if (!strcmp(n->name,"Bone_L_Thigh")) {joint->motion=4; motions|=8;}
            if (!strcmp(n->name,"Bone_R_Thigh")) {joint->motion=5; motions|=16;}
            if (!strcmp(n->name,"Bone_L_Calf")) {joint->motion=6; motions|=32;}
            if (!strcmp(n->name,"Bone_R_Calf")) {joint->motion=7; motions|=64;}
            if (!strcmp(n->name,"Bone_L_Forearm")) {joint->motion=8; motions|=128;}
            if (!strcmp(n->name,"Bone_R_Forearm")) {joint->motion=9; motions|=256;}
            if (!strcmp(n->name,"Bone_Spine1")) {joint->motion=10; motions|=512;}
        }
    }
    return motions==1023;
}

static void hd_affine_identity(float m[12]) {
    memset(m,0,12*sizeof(float)); m[0]=m[5]=m[10]=1;
}
static void hd_affine_mul(const float a[12],const float b[12],float out[12]) {
    float t[12];
    for (int row=0;row<3;row++) {
        for (int col=0;col<3;col++) {
            t[4*row+col]=a[4*row]*b[col]+a[4*row+1]*b[4+col]+a[4*row+2]*b[8+col];
        }
        t[4*row+3]=a[4*row]*b[3]+a[4*row+1]*b[7]+a[4*row+2]*b[11]+a[4*row+3];
    }
    memcpy(out,t,sizeof(t));
}
static void hd_rotate(float r[12],int axis,float angle) {
    float a[12]; hd_affine_identity(a);
    float c=cosf(angle),s=sinf(angle);
    if(axis==0) {a[5]=c;a[6]=-s;a[9]=s;a[10]=c;}
    else if(axis==1) {a[0]=c;a[2]=s;a[8]=-s;a[10]=c;}
    else {a[0]=c;a[1]=-s;a[4]=s;a[5]=c;}
    hd_affine_mul(a,r,r);
}
static int hd_pose_joint(int i,float phase,float stride,float blend,int enabled) {
    HDJoint *j=&hd_joints[i];
    if (j->state==2) return 1;
    if (j->state==1) return 0; /* guard against malformed hierarchy */
    j->state=1;
    if (j->parent>=0) {
        if ((size_t)j->parent>=hd_joint_count || !hd_pose_joint(j->parent,phase,stride,blend,enabled)) return 0;
        memcpy(j->delta,hd_joints[j->parent].delta,sizeof(j->delta));
    } else hd_affine_identity(j->delta);
    if (enabled && j->motion) {
        float r[12]; hd_affine_identity(r);
        float swing=sinf(stride), idle=1.0f-blend;
        switch(j->motion) {
        case 1: hd_rotate(r,2,-0.83f+0.12f*idle*sinf(phase)); hd_rotate(r,0,0.65f*blend*swing); break;
        case 2: hd_rotate(r,2, 0.83f+0.12f*idle*sinf(phase+1.1f)); hd_rotate(r,0,-0.65f*blend*swing); break;
        case 3: hd_rotate(r,1,0.18f*idle*sinf(phase+0.7f)); hd_rotate(r,0,-0.10f*blend); break;
        case 4: hd_rotate(r,0,-0.58f*blend*swing); break;
        case 5: hd_rotate(r,0, 0.58f*blend*swing); break;
        case 6: hd_rotate(r,0,-0.65f*blend*fmaxf(0.0f,-swing)); break;
        case 7: hd_rotate(r,0,-0.65f*blend*fmaxf(0.0f, swing)); break;
        case 8: case 9: hd_rotate(r,0,-0.35f*blend); break;
        case 10: hd_rotate(r,0,0.13f*blend+0.025f*idle*sinf(phase)); break;
        }
        for (int k=0;k<3;k++) r[4*k+3]=j->pivot[k]-
            (r[4*k]*j->pivot[0]+r[4*k+1]*j->pivot[1]+r[4*k+2]*j->pivot[2]);
        hd_affine_mul(j->delta,r,j->delta);
    }
    j->state=2;
    return 1;
}

typedef struct { uint64_t last; float idle, stride, blend; int initialized; } HDMotion;
static HDMotion hd_motion[5];
static int hd_last_player=-1;
static int hd_update_pose(int player,float speed) {
    if (!hd_joint_count) return 1;
    if (!hd_skin_vertices || hd_skin_count!=hd_skin_capacity) return 0;
    if(player<0 || player>=4) player=4;
    uint64_t now=SDL_GetTicks();
    HDMotion *m=&hd_motion[player];
    if (hd_pose_ready && hd_last_player==player && now-hd_last_pose<8) return 1;
    float dt=m->initialized ? (float)(now-m->last)*0.001f : 0.0f;
    if(dt>0.25f) {dt=0.0f;m->blend=0.0f;}
    m->last=now;m->initialized=1;
    const char *test=SDL_getenv("CRASHBASH_HD_ANIM");
    int enabled=!(test && !strcmp(test,"0"));
    float target=fminf(1.0f,fmaxf(0.0f,speed/80.0f));
    m->blend+=(target-m->blend)*fminf(1.0f,dt*12.0f);
    m->idle=fmodf(m->idle+dt*6.283185307f/1.35f,6.283185307f);
    float hz=fminf(3.2f,fmaxf(1.0f,speed/85.0f));
    m->stride=fmodf(m->stride+dt*6.283185307f*hz,6.283185307f);
    for (size_t i=0;i<hd_joint_count;i++) hd_joints[i].state=0;
    for (size_t i=0;i<hd_joint_count;i++) if (!hd_pose_joint((int)i,m->idle,m->stride,m->blend,enabled)) return 0;
    for (size_t i=0;i<hd_skin_count;i++) {
        HDVertex *v=&hd_skin_vertices[i];
        float out[3]={0,0,0};
        for (int k=0;k<8;k++) if (v->weights[k]>0) {
            const float *m=hd_joints[v->joints[k]].delta;
            for (int row=0;row<3;row++) out[row]+=v->weights[k]*(
                m[4*row]*v->bind[0]+m[4*row+1]*v->bind[1]+m[4*row+2]*v->bind[2]+m[4*row+3]);
        }
        if (!isfinite(out[0]) || !isfinite(out[1]) || !isfinite(out[2])) return 0;
        memcpy(v->posed,out,sizeof(out));
    }
    if (!hd_pose_ready) fprintf(stderr,"HD skeletal: first pose calculated in %llu ms, animation %s\n",
        (unsigned long long)(SDL_GetTicks()-now),enabled?"idle/run":"bind pose");
    hd_pose_ready=1; hd_last_pose=now; hd_last_player=player;
    return 1;
}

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
    fprintf(stderr,"CRASHBASH_HD_03B_LOCOMOTION\n");
    cgltf_options opt = {0}; cgltf_data *d = NULL;
    size_t i,j,k,c=0,vertex_capacity=0; int ok=0;
    const cgltf_skin *skin=NULL;
    float lo[3]={INFINITY,INFINITY,INFINITY}, hi[3]={-INFINITY,-INFINITY,-INFINITY};
    if(cgltf_parse_file(&opt,path,&d)!=cgltf_result_success ||
       cgltf_load_buffers(&opt,d,path)!=cgltf_result_success || cgltf_validate(d)!=cgltf_result_success) goto done;
    if (d->skins_count) {
        if (d->skins_count!=1 || !hd_init_skin(&d->skins[0])) goto done;
        skin=&d->skins[0];
    }
    for(i=0;i<d->nodes_count;i++) if(d->nodes[i].mesh) {
        if (skin && d->nodes[i].skin!=skin) goto done;
        const cgltf_mesh *m=d->nodes[i].mesh;
        for(j=0;j<m->primitives_count;j++) {
            const cgltf_primitive *p=&m->primitives[j]; const cgltf_accessor *a=NULL;
            if(p->type!=cgltf_primitive_type_triangles || p->has_draco_mesh_compression) goto done;
            for(k=0;k<p->attributes_count;k++) if(p->attributes[k].type==cgltf_attribute_type_position) a=p->attributes[k].data;
            if(!a || a->type!=cgltf_type_vec3) goto done;
            size_t ni=p->indices?p->indices->count:a->count;
            if(ni%3 || ni/3>200000-c) goto done;
            c+=ni/3;
            if (a->count>HD_MAX_SKIN_VERTICES-vertex_capacity) goto done;
            vertex_capacity+=a->count;
        }
    }
    if(!c || !(hd_faces=calloc(c,sizeof(*hd_faces)))) goto done;
    if (skin) {
        if (!vertex_capacity || !(hd_skin_vertices=calloc(vertex_capacity,sizeof(*hd_skin_vertices)))) goto done;
        hd_skin_capacity=vertex_capacity;
    }
    if (d->images_count>HD_IMAGES) goto done;
    hd_image_count=d->images_count;
    int repeats[HD_IMAGES]={0};
    for (i=0;i<hd_image_count;i++) repeats[i]=1;
    for(i=0;i<d->nodes_count;i++) if(d->nodes[i].mesh) {
        const cgltf_node *n=&d->nodes[i]; float mat[16]; cgltf_node_transform_world(n,mat);
        for(j=0;j<n->mesh->primitives_count;j++) {
            const cgltf_primitive *p=&n->mesh->primitives[j]; const cgltf_accessor *a=NULL,*uv=NULL,*js[2]={NULL,NULL},*ws[2]={NULL,NULL};
            int image=-1;
            for(k=0;k<p->attributes_count;k++) {
                if(p->attributes[k].type==cgltf_attribute_type_position) a=p->attributes[k].data;
                if(p->attributes[k].type==cgltf_attribute_type_texcoord && p->attributes[k].index==0) uv=p->attributes[k].data;
                if (p->attributes[k].index>=0 && p->attributes[k].index<2) {
                    if (p->attributes[k].type==cgltf_attribute_type_joints) js[p->attributes[k].index]=p->attributes[k].data;
                    if (p->attributes[k].type==cgltf_attribute_type_weights) ws[p->attributes[k].index]=p->attributes[k].data;
                }
            }
            if (p->material && p->material->has_pbr_metallic_roughness && uv && uv->count==a->count) {
                const cgltf_texture_view *tv=&p->material->pbr_metallic_roughness.base_color_texture;
                if (tv->texture && tv->texture->image && tv->texcoord==0)
                    image=(int)(tv->texture->image-d->images);
            }
            if (image<0 || (size_t)image>=hd_image_count) image=-1;
            size_t base=hd_skin_count;
            if (skin) {
                if (!js[0] || !ws[0] || (!!js[1]!=!!ws[1]) || a->count>hd_skin_capacity-base) goto done;
                for (int set=0;set<2;set++) if (js[set] &&
                    (js[set]->type!=cgltf_type_vec4 || ws[set]->type!=cgltf_type_vec4 ||
                    js[set]->count!=a->count || ws[set]->count!=a->count)) goto done;
                for (size_t ix=0;ix<a->count;ix++) {
                    HDVertex *v=&hd_skin_vertices[base+ix];
                    float q[3], sum=0;
                    if (!cgltf_accessor_read_float(a,ix,q,3)) goto done;
                    for (int t=0;t<3;t++) {
                        v->bind[t]=mat[t]*q[0]+mat[4+t]*q[1]+mat[8+t]*q[2]+mat[12+t];
                        if (!isfinite(v->bind[t])) goto done;
                    }
                    memcpy(v->posed,v->bind,sizeof(v->bind));
                    for (int set=0;set<2;set++) if (js[set]) {
                        cgltf_uint jj[4]; float ww[4];
                        if (!cgltf_accessor_read_uint(js[set],ix,jj,4) ||
                            !cgltf_accessor_read_float(ws[set],ix,ww,4)) goto done;
                        for (int t=0;t<4;t++) {
                            if (!isfinite(ww[t]) || ww[t]<0 || jj[t]>=hd_joint_count) goto done;
                            v->joints[set*4+t]=(uint16_t)jj[t];
                            v->weights[set*4+t]=ww[t]; sum+=ww[t];
                        }
                    }
                    if (!isfinite(sum) || sum<0.00001f) goto done;
                    for (int t=0;t<8;t++) v->weights[t]/=sum;
                }
                hd_skin_count+=a->count;
            }
            size_t ni=p->indices?p->indices->count:a->count;
            for(k=0;k<ni;k+=3) {
                HDFace *f=&hd_faces[hd_count++]; f->color=hd_color(n); f->image=image;
                for(int v=0;v<3;v++) {
                    size_t ix=p->indices?cgltf_accessor_read_index(p->indices,k+v):k+v; float q[3];
                    if(ix>=a->count || !cgltf_accessor_read_float(a,ix,q,3)) goto done;
                    f->p[v].skin_index=skin?(uint32_t)(base+ix):0;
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
    if (skin) {
        if (hd_skin_count!=hd_skin_capacity) goto done;
        fprintf(stderr,"HD skeletal: loaded %zu joints, %zu vertices, up to 8 influences\n",hd_joint_count,hd_skin_count);
    }
    ok=1;
done:
    if(d)cgltf_free(d);
    if(!ok){free(hd_skin_vertices);hd_skin_vertices=NULL;hd_skin_count=hd_skin_capacity=hd_joint_count=0;hd_pose_ready=0;free(hd_faces);hd_faces=NULL;hd_count=0; for(i=0;i<hd_image_count;i++){free(hd_images[i].pixels);hd_images[i].pixels=NULL;}}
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

/* Skeletal in-world replacement, only called by the opt-in Crate Crush hook.
 * Uses the active game's view transform; no gameplay data is written. */
int gfx_hd_character(int layer, int otz_add, int ot_len, int player, int speed) {
    const char *path=SDL_getenv("CRASHBASH_HD_CHARACTER");
    if(!path || !*path || !MarkOwner || layer<0 || layer>=4096 || ot_len<=0) return 0;
    if(!hd_attempted) { hd_attempted=1; hd_load_preview(path); }
    if(!hd_count || hd_count>(size_t)(MAX_TRIS-NumTris) || !hd_update_pose(player,fabsf((float)speed))) return 0;
    const GfxTex *tex[HD_IMAGES]={0};
    for(size_t i=0;i<hd_image_count;i++) {
        tex[i]=hd_art(i);
        if(!tex[i]) return 0; /* keep original model if atlas cannot accommodate HD textures */
    }
    /* Original standing Crash's head is around y=-380, feet near y=0.
       GLB is Y-up; the game's Y is down, and forward is -Z. */
    float height=400.0f;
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
            const float *p=hd_joint_count?hd_skin_vertices[f->p[j].skin_index].posed:f->p[j].p;
            float x=(p[0]-hd_center[0])*scale;
            float y=-(p[1]-hd_bottom)*scale;
            float z=-(p[2]-hd_center[2])*scale;
            float xx=co*x+si*z,zz=-si*x+co*z;
            if(!isfinite(xx)||!isfinite(y)||!isfinite(zz)||fabsf(xx)>32760||fabsf(y)>32760||fabsf(zz)>32760) {valid=0;break;}
            SVECTOR projected_vertex={(short)lroundf(xx),(short)lroundf(y),(short)lroundf(zz),0};
            project_point(&projected_vertex,&q[j]);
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
        fprintf(stderr,"HD character: in-world Crash submitted %d / %zu triangles (%s), height %.0f, light %u\n",NumTris-start,hd_count,hd_joint_count?"CPU idle/run":"static pose",height,light);
        if(Window) SDL_SetWindowTitle(Window,"Crash Bash HD 0.3b");
        reported=1;
    }
    return 1;
}

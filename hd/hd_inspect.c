/* Independent static GLB loader prototype. No PS1 mesh conversion. */
#define CGLTF_IMPLEMENTATION
#include "cgltf.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

typedef struct { float position[3], uv[2], normal[3]; } Vertex;
typedef struct { Vertex *vertices; uint32_t *indices; size_t nv, ni; } Mesh;
static void mesh_free(Mesh *m) {
    free(m->vertices); free(m->indices); *m = (Mesh){0};
}
static int mesh_load(const cgltf_primitive *p, Mesh *m) {
    const cgltf_accessor *pos = NULL, *uv = NULL, *normal = NULL;
    size_t i;
    if (p->type != cgltf_primitive_type_triangles || p->has_draco_mesh_compression) return 0;
    for (i=0;i<p->attributes_count;i++) {
        const cgltf_attribute *a=&p->attributes[i];
        if (a->type==cgltf_attribute_type_position) pos=a->data;
        if (a->type==cgltf_attribute_type_texcoord && a->index==0) uv=a->data;
        if (a->type==cgltf_attribute_type_normal) normal=a->data;
    }
    if (!pos || pos->type!=cgltf_type_vec3 || !pos->count || pos->count>UINT32_MAX ||
        pos->count>SIZE_MAX/sizeof(Vertex) ||
        (uv && (uv->count!=pos->count || uv->type!=cgltf_type_vec2)) ||
        (normal && (normal->count!=pos->count || normal->type!=cgltf_type_vec3))) return 0;
    m->nv=pos->count; m->ni=p->indices?p->indices->count:m->nv;
    if (!m->ni || m->ni%3 || m->ni>SIZE_MAX/sizeof(uint32_t)) goto fail;
    m->vertices=calloc(m->nv,sizeof(Vertex));
    m->indices=malloc(m->ni*sizeof(uint32_t));
    if (!m->vertices || !m->indices) goto fail;
    for (i=0;i<m->nv;i++) {
        Vertex *v=&m->vertices[i];
        if (!cgltf_accessor_read_float(pos,i,v->position,3) ||
            (uv && !cgltf_accessor_read_float(uv,i,v->uv,2)) ||
            (normal && !cgltf_accessor_read_float(normal,i,v->normal,3))) goto fail;
        for (size_t j=0;j<3;j++) if (!isfinite(v->position[j]) || !isfinite(v->normal[j])) goto fail;
        for (size_t j=0;j<2;j++) if (!isfinite(v->uv[j])) goto fail;
    }
    for (i=0;i<m->ni;i++) {
        size_t idx=p->indices?cgltf_accessor_read_index(p->indices,i):i;
        if (idx>=m->nv) goto fail;
        m->indices[i]=(uint32_t)idx;
    }
    return 1;
fail:
    mesh_free(m); return 0;
}
int main(int argc,char **argv) {
    cgltf_options opt={0}; cgltf_data *d=NULL;
    size_t triangles=0, vertices=0, count=0, i,j,k=0;
    Mesh *meshes=NULL;
    int rc=1;
    if (argc!=2) { fprintf(stderr,"Usage: hd-inspect model.glb\n"); return 2; }
    if (cgltf_parse_file(&opt,argv[1],&d)!=cgltf_result_success ||
        d->file_type!=cgltf_file_type_glb ||
        cgltf_load_buffers(&opt,d,argv[1])!=cgltf_result_success ||
        cgltf_validate(d)!=cgltf_result_success) { fprintf(stderr,"Invalid or unsupported GLB\n"); goto done; }
    for (i=0;i<d->meshes_count;i++) {
        if (d->meshes[i].primitives_count>SIZE_MAX-count) goto done;
        count+=d->meshes[i].primitives_count;
    }
    if (!count || count>SIZE_MAX/sizeof(Mesh)) goto done;
    meshes=calloc(count,sizeof(Mesh)); if (!meshes) goto done;
    for (i=0;i<d->meshes_count;i++) for (j=0;j<d->meshes[i].primitives_count;j++) {
        Mesh *m=&meshes[k++];
        if (!mesh_load(&d->meshes[i].primitives[j],m)) { fprintf(stderr,"Unsupported mesh %zu:%zu\n",i,j); goto done; }
        if (m->nv>SIZE_MAX-vertices || m->ni/3>SIZE_MAX-triangles) goto done;
        vertices+=m->nv; triangles+=m->ni/3;
    }
    printf("Meshes: %zu\nPrimitives: %zu\nVertices: %zu\nTriangles: %zu\nMaterials: %zu\nImages: %zu\n",d->meshes_count,count,vertices,triangles,d->materials_count,d->images_count);
    rc=0;
done:
    if (meshes) for (i=0;i<count;i++) mesh_free(&meshes[i]);
    free(meshes); if (d) cgltf_free(d); return rc;
}
